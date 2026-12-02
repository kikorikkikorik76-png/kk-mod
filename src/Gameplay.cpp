#include "Gameplay.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace gp {
    bool isFlying(Mode mode) {
        return mode == Mode::Ship || mode == Mode::Ufo || mode == Mode::Wave;
    }

    int portalId(Mode mode) {
        switch (mode) {
            case Mode::Cube: return 12;
            case Mode::Ship: return 13;
            case Mode::Ball: return 47;
            case Mode::Ufo: return 111;
            case Mode::Wave: return 660;
            case Mode::Robot: return 745;
            case Mode::Spider: return 1331;
            default: return 1933;
        }
    }

    namespace {
        // splitmix64
        std::uint64_t next(std::uint64_t& state) {
            state += 0x9E3779B97F4A7C15ull;
            auto z = state;
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            return z ^ (z >> 31);
        }

        // Число от min до max включительно
        int range(std::uint64_t& state, int min, int max) {
            if (max <= min) return min;
            return min + static_cast<int>(next(state) % static_cast<std::uint64_t>(max - min + 1));
        }

        bool chance(std::uint64_t& state, double probability) {
            return static_cast<double>(next(state) >> 11) / 9007199254740992.0 < probability;
        }

        int speedIndex(float vx) {
            int best = 1;
            float distance = 1e9f;
            for (int i = 0; i < 5; i++) {
                float d = std::abs(vx - SPEED_UNITS[i]);
                if (d < distance) {
                    distance = d;
                    best = i;
                }
            }
            return best;
        }
    }

    Director::Director(Settings const& settings) : m_s(settings) {
        static constexpr double MARGIN[10] = { 40, 34, 28, 23, 18, 14, 10, 7, 4, 2 };
        static constexpr double DENSITY[10] = { .30, .38, .46, .54, .62, .70, .78, .84, .90, .95 };
        static constexpr int GROUP[10] = { 1, 1, 2, 2, 2, 3, 3, 3, 3, 3 };
        static constexpr int HEIGHT[10] = { 1, 1, 2, 2, 2, 3, 3, 4, 4, 4 };
        static constexpr double EMPTY[10] = { .55, .45, .38, .30, .24, .18, .12, .08, .05, .03 };
        static constexpr double SPIKE_CHANCE[10] = { .55, .6, .65, .7, .75, .8, .85, .9, .9, .95 };
        static constexpr int SEG_MIN[10] = { 16, 14, 12, 10, 10, 8, 8, 6, 6, 4 };
        static constexpr int SEG_MAX[10] = { 32, 28, 26, 22, 20, 18, 16, 14, 12, 10 };

        int d = std::clamp(m_s.difficulty, 0, 9);
        m_s.bpm = std::clamp(m_s.bpm, 30.0, 400.0);
        m_p = { MARGIN[d], DENSITY[d], d < 4 ? 1 : 2, GROUP[d], HEIGHT[d], EMPTY[d], SPIKE_CHANCE[d], SEG_MIN[d], SEG_MAX[d] };
        m_rng = static_cast<std::uint64_t>(m_s.seed) * 0x2545F4914F6CDD1Dull + 12345;
        m_period = 60.0 / m_s.bpm;
        m_warmup = std::max(2.0, 4.0 * m_period);
        m_winCols = std::clamp(static_cast<long>(std::lround(311.58 * m_period / 30.0)), 4L, 14L);
    }

    void Director::press(std::vector<Command>& commands) {
        if (m_holding) return;
        Command c;
        c.type = Command::Type::Press;
        commands.push_back(c);
        m_holding = true;
        m_presses++;
    }

    void Director::release(std::vector<Command>& commands) {
        if (!m_holding) return;
        Command c;
        c.type = Command::Type::Release;
        commands.push_back(c);
        m_holding = false;
    }

    double Director::segmentLength() {
        return m_period * range(m_rng, m_p.segMin, m_p.segMax);
    }

    void Director::update(Sample const& s, std::vector<Command>& commands, std::vector<Hazard>& hazards) {
        bool first = m_hist.empty();
        Sample previous = first ? s : m_hist.back();

        // Игрок не должен идти назад: начался новый заход
        if (!first && s.x < previous.x - 1.f) return;

        if (first) {
            m_t0 = s.time;
            m_x0 = s.x;
            m_mode = s.mode;
            double step = m_period / m_p.subdiv;
            m_nextEvent = m_s.offset + std::ceil((s.time - m_s.offset) / step) * step;
            m_nextTransition = s.time + m_warmup + segmentLength();
        }

        double dt = s.time - previous.time;
        if (dt > 1e-5) {
            float vx = static_cast<float>((s.x - previous.x) / dt);
            float vy = static_cast<float>((s.y - previous.y) / dt);
            m_vx = m_vx * 0.8f + vx * 0.2f;
            m_vy = m_vy * 0.5f + vy * 0.5f;
            if (isFlying(s.mode) && std::abs(m_vy) < 30.f) m_stuck += dt;
            else m_stuck = 0.0;
        }

        if (m_segs.empty() || m_segs.back().mode != s.mode) {
            Seg seg;
            seg.mode = s.mode;
            m_segs.push_back(seg);
        }
        auto& seg = m_segs.back();
        seg.floor = std::min(seg.floor, s.y - s.height / 2.f);
        seg.ceil = std::max(seg.ceil, s.y + s.height / 2.f);
        m_seg.push_back(static_cast<int>(m_segs.size()) - 1);
        m_hist.push_back(s);

        if (s.mode != m_mode) {
            m_mode = s.mode;
            release(commands);
            m_releaseAt = -1.0;
            m_stuck = 0.0;
        }

        if (first) m_ys = s.y;
        else if (dt > 0.0) m_ys += (s.y - m_ys) * static_cast<float>(std::min(1.0, dt / 0.4));

        this->checkPortals(s, commands);
        this->control(s, commands);
        if (m_settleX < 0.f) this->guard(s, commands);
        this->walls(s, hazards);
        this->processColumns(false, hazards);
    }

    void Director::finish(std::vector<Hazard>& hazards) {
        if (m_hist.empty()) return;
        this->processColumns(true, hazards);
    }

    void Director::control(Sample const& s, std::vector<Command>& commands) {
        if (m_releaseAt >= 0.0 && s.time >= m_releaseAt) {
            release(commands);
            m_releaseAt = -1.0;
        }

        bool settling = m_settleX >= 0.f;
        if (settling && s.x >= m_settleX) {
            m_settleX = -1.f;
            settling = false;
            m_nextTransition = s.time + segmentLength();
        }
        if (settling) {
            this->holdLevel(s, commands);
            return;
        }

        if (s.time >= m_nextTransition && s.time >= m_t0 + m_warmup) {
            // Портал ставится только когда игрок на поверхности или летит, чтобы он точно его задел
            bool ready = isFlying(s.mode) || (s.onGround && !m_holding);
            if (ready && this->schedule(s, commands)) {
                this->holdLevel(s, commands);
                return;
            }
        }

        double step = m_period / m_p.subdiv;
        while (m_nextEvent <= s.time) {
            double eventTime = m_nextEvent;
            m_nextEvent += step;
            // Пропущенные из-за лага доли не догоняем
            if (s.time - eventTime > step * 1.5) continue;
            if (eventTime < m_t0 + m_warmup) continue;
            this->act(s, eventTime, commands);
        }
    }

    // Действие игрока на доле: нажатие всегда в момент доли
    void Director::act(Sample const& s, double eventTime, std::vector<Command>& commands) {
        bool force = isFlying(s.mode) && m_stuck > 0.4;
        if (!force && !chance(m_rng, m_p.density)) return;

        switch (s.mode) {
            case Mode::Cube:
                if (s.onGround && !m_holding && eventTime - m_lastTap > 0.15) {
                    press(commands);
                    m_releaseAt = s.time + 0.06;
                    m_lastTap = eventTime;
                }
                break;
            case Mode::Robot:
                if (s.onGround && !m_holding && eventTime - m_lastTap > 0.2) {
                    press(commands);
                    m_releaseAt = s.time + 0.08 + 0.17 * (range(m_rng, 0, 100) / 100.0);
                    m_lastTap = eventTime;
                }
                break;
            case Mode::Ball:
            case Mode::Spider:
            case Mode::Swing:
                if ((s.onGround || s.mode == Mode::Swing) && !m_holding && eventTime - m_lastTap > 0.2) {
                    press(commands);
                    m_releaseAt = s.time + 0.05;
                    m_lastTap = eventTime;
                }
                break;
            case Mode::Ufo: {
                // Под потолком не прыгаем
                auto it = m_corr.find(static_cast<long>(std::floor(s.x / 30.f)));
                if (it != m_corr.end()) {
                    float center = (it->second.first + it->second.second) / 2.f;
                    float limit = (it->second.second - it->second.first) / 2.f * 0.3f;
                    if (s.y + 0.2f * m_vy > center + limit) break;
                }
                if (!m_holding && eventTime - m_lastTap > 0.08) {
                    press(commands);
                    m_releaseAt = s.time + 0.04;
                    m_lastTap = eventTime;
                }
                break;
            }
            case Mode::Ship:
            case Mode::Wave:
                if (m_holding) release(commands);
                else press(commands);
                m_stuck = 0.0;
                break;
        }
    }

    // Перед порталом игрок держится на одной высоте, чтобы точно его пройти
    void Director::holdLevel(Sample const& s, std::vector<Command>& commands) {
        switch (s.mode) {
            case Mode::Ship: {
                bool want = s.y + 0.15f * m_vy < m_settleY;
                if (want) press(commands);
                else release(commands);
                break;
            }
            case Mode::Ufo:
                if (s.y + 0.12f * m_vy < m_settleY && s.time - m_lastTap > 0.12 && !m_holding) {
                    press(commands);
                    m_releaseAt = s.time + 0.04;
                    m_lastTap = s.time;
                }
                break;
            case Mode::Wave:
                if (s.time - m_lastToggle >= 0.1) {
                    if (m_holding) release(commands);
                    else press(commands);
                    m_lastToggle = s.time;
                }
                break;
            default:
                break;
        }
    }

    bool Director::schedule(Sample const& s, std::vector<Command>& commands) {
        std::vector<Mode> candidates;
        for (int i = 0; i < MODE_COUNT; i++) {
            if (m_s.modes[i] && static_cast<Mode>(i) != s.mode) candidates.push_back(static_cast<Mode>(i));
        }
        bool doMode = !candidates.empty() && chance(m_rng, 0.85);

        int d = std::clamp(m_s.difficulty, 0, 9);
        std::vector<int> allowed;
        if (d <= 1) allowed = { 0, 1 };
        else if (d <= 4) allowed = { 1, 2 };
        else if (d <= 7) allowed = { 1, 2, 3 };
        else allowed = { 2, 3, 4 };
        int current = speedIndex(m_vx);
        std::erase(allowed, current);
        bool doSpeed = m_s.speeds && !allowed.empty() && chance(m_rng, 0.5);
        bool doSize = m_s.sizes && d >= 2 && chance(m_rng, 0.3);

        if (!doMode && !doSpeed && !doSize) {
            m_nextTransition = s.time + m_period * 4.0;
            return false;
        }

        // Портал только за уже построенным коридором, чтобы пол и потолок под новый режим считались заново
        float x = std::max(s.x + std::max(240.f, m_vx * 1.0f), static_cast<float>(m_wallCol) * 30.f + 60.f);
        m_settleY = s.y;
        auto add = [&](int id, int kind, int value) {
            Command c;
            c.type = Command::Type::Portal;
            c.id = id;
            c.x = x;
            c.y = s.y;
            c.handle = m_nextHandle++;
            commands.push_back(c);
            m_portals.push_back({ c.handle, kind, value, x, false });
            m_forbidden.push_back({ x - 60.f, x + 60.f });
            m_portalsPlaced++;
            m_settleX = x + 30.f;
            x += 75.f;
        };

        if (doSpeed) {
            int index = allowed[range(m_rng, 0, static_cast<int>(allowed.size()) - 1)];
            add(SPEED_PORTALS[index], 1, index);
        }
        if (doSize) add(s.mini ? BIG_PORTAL : MINI_PORTAL, 2, s.mini ? 0 : 1);
        if (doMode) {
            Mode target = candidates[range(m_rng, 0, static_cast<int>(candidates.size()) - 1)];
            add(portalId(target), 0, static_cast<int>(target));
        }
        return true;
    }

    void Director::checkPortals(Sample const& s, std::vector<Command>& commands) {
        for (auto& p : m_portals) {
            if (p.checked || s.x < p.x + 90.f) continue;
            p.checked = true;

            bool ok = true;
            if (p.kind == 0) ok = static_cast<int>(s.mode) == p.value;
            else if (p.kind == 1) ok = std::abs(m_vx - SPEED_UNITS[p.value]) < SPEED_UNITS[p.value] * 0.1f;
            else ok = s.mini == (p.value == 1);

            // Игрок не заметил портал: убираем его, чтобы уровень не врал
            if (!ok) {
                Command c;
                c.type = Command::Type::RemovePortal;
                c.handle = p.handle;
                commands.push_back(c);
                m_portalsRemoved++;
            }
        }
    }

    void Director::processColumns(bool all, std::vector<Hazard>& hazards) {
        double margin = m_p.margin;
        auto const& last = m_hist.back();
        if (!m_colInit) {
            auto const& first = m_hist.front();
            m_nextCol = static_cast<long>(std::floor((first.x - first.width / 2.f - margin) / 30.0));
            m_colInit = true;
        }

        long finalCol;
        if (all) finalCol = static_cast<long>(std::floor((last.x + last.width / 2.f + margin) / 30.0)) + 1;
        else finalCol = static_cast<long>(std::floor((last.x - last.width / 2.f - margin - 30.0) / 30.0)) - 1;

        for (long c = m_nextCol; c <= finalCol; c++) this->processColumn(c, hazards);
        m_nextCol = std::max(m_nextCol, finalCol + 1);

        if (all) {
            this->flush(m_floorRun, false, hazards);
            this->flush(m_ceilRun, true, hazards);
        }
    }

    void Director::processColumn(long index, std::vector<Hazard>& hazards) {
        float margin = static_cast<float>(m_p.margin);
        float lo = static_cast<float>(index) * 30.f - margin;
        float hi = static_cast<float>(index) * 30.f + 30.f + margin;

        // Находим кадры, которые находятся рядом с этим столбцом
        auto begin = std::lower_bound(m_hist.begin(), m_hist.end(), lo - 45.f,
            [](Sample const& a, float value) { return a.x < value; });

        float bottom = 1e9f;
        float top = -1e9f;
        int segment = -1;
        bool mixed = false;
        for (auto it = begin; it != m_hist.end() && it->x <= hi + 45.f; ++it) {
            if (it->x + it->width / 2.f < lo || it->x - it->width / 2.f > hi) continue;
            bottom = std::min(bottom, it->y - it->height / 2.f);
            top = std::max(top, it->y + it->height / 2.f);
            int id = m_seg[it - m_hist.begin()];
            if (segment >= 0 && id != segment) mixed = true;
            segment = id;
        }

        bool usable = segment >= 0 && !mixed;
        float centerX = static_cast<float>(index) * 30.f + 15.f;
        // В начале игроку нужно время освоиться, рядом с порталами ничего не ставим
        if (centerX < m_x0 + 600.f) usable = false;
        for (auto const& range : m_forbidden) {
            if (centerX >= range.first && centerX <= range.second) usable = false;
        }
        if (!usable) {
            this->flush(m_floorRun, false, hazards);
            this->flush(m_ceilRun, true, hazards);
            return;
        }

        auto const& seg = m_segs[segment];
        Mode mode = seg.mode;
        auto corridor = m_corr.find(index);
        if (corridor == m_corr.end()) {
            this->flush(m_floorRun, false, hazards);
            this->flush(m_ceilRun, true, hazards);
            return;
        }
        bool bounded = isFlying(mode) || mode == Mode::Ball;

        // Стиль участка одинаков на протяжении одной доли
        long window = index / m_winCols;
        std::uint64_t style = m_s.seed * 0x9E3779B1ull + static_cast<std::uint64_t>(window + 1000) * 0xD1B54A32D192ED03ull;
        next(style);
        bool empty = chance(style, m_p.empty);
        bool floorOn = !empty && chance(style, 0.85);
        bool ceilOn = !empty && bounded && chance(style, 0.7);
        bool spike = chance(style, m_p.spike);

        float floorBase = corridor->second.first;
        float ceilBase = corridor->second.second;
        int floorRows = static_cast<int>(std::floor((bottom - margin - floorBase) / 30.f));
        int ceilRows = static_cast<int>(std::floor((ceilBase - (top + margin)) / 30.f));

        Col col { index, segment, mode, floorBase, ceilBase, floorRows, ceilRows, spike, window };

        auto push = [&](std::vector<Col>& run, bool ceiling, bool enabled, int rows) {
            bool candidate = enabled && rows >= 1;
            if (!candidate) {
                this->flush(run, ceiling, hazards);
                return;
            }
            if (!run.empty() && (run.back().index != index - 1 || run.back().seg != segment || run.back().window != window)) {
                this->flush(run, ceiling, hazards);
            }
            run.push_back(col);
        };
        push(m_floorRun, false, floorOn, floorRows);
        push(m_ceilRun, true, ceilOn, ceilRows);
    }

    // Превращает ряд свободных столбцов в препятствия
    void Director::flush(std::vector<Col>& run, bool ceiling, std::vector<Hazard>& hazards) {
        if (run.empty()) return;

        Mode mode = run.front().mode;
        bool bounded = isFlying(mode) || mode == Mode::Ball;
        int length = static_cast<int>(run.size());
        int start = 0;
        int count = length;
        int maxHeight = bounded ? 20 : m_p.hmax;

        if (!bounded) {
            // Группы шипов: чем сложнее, тем чаще самые широкие
            bool widest = chance(m_rng, m_s.difficulty * 0.08);
            count = std::min(length, widest ? m_p.maxGroup : range(m_rng, 1, m_p.maxGroup));
            start = (length - count) / 2;
        }

        for (int k = start; k < start + count; k++) {
            auto const& col = run[k];
            int rows = ceiling ? col.ceilRows : col.floorRows;
            int height = std::clamp(rows, 1, maxHeight);
            float x = static_cast<float>(col.index) * 30.f + 15.f;

            for (int r = 0; r < height; r++) {
                bool tip = r == height - 1;
                Hazard h;
                h.id = tip && col.spike ? SPIKE : BLOCK;
                h.x = x;
                h.flipY = ceiling && tip && col.spike;
                h.y = ceiling
                    ? col.ceilBase - 30.f * static_cast<float>(r) - 15.f
                    : col.floorBase + 30.f * static_cast<float>(r) + 15.f;
                hazards.push_back(h);
                m_hazardsPlaced++;
            }
        }
        run.clear();
    }
}

namespace gp {
    int Director::corridorRows(Mode mode) const {
        int extra = (9 - std::clamp(m_s.difficulty, 0, 9)) / 2;
        switch (mode) {
            case Mode::Ship: return 7 + extra;
            case Mode::Ufo: return 8 + extra;
            case Mode::Wave: {
                int rows = static_cast<int>(std::ceil(m_vx * (m_period / m_p.subdiv) / 30.0)) + 3 + extra;
                return std::clamp(rows, 6, 14);
            }
            case Mode::Ball: return 8;
            default: return 8;
        }
    }

    // Режим игрока в столбце впереди с учётом уже поставленных порталов
    Mode Director::modeAt(float x) const {
        Mode mode = m_mode;
        for (auto const& p : m_portals) {
            if (p.kind == 0 && !p.checked && p.x <= x) mode = static_cast<Mode>(p.value);
        }
        return mode;
    }

    // Каждый кадр достраивает пол и потолок на расстоянии вперёд от игрока
    void Director::walls(Sample const& s, std::vector<Hazard>& hazards) {
        if (!m_wallInit) {
            m_wallInit = true;
            m_wallCol = static_cast<long>(std::floor(s.x / 30.f));
            m_floor = std::max(0.f, std::floor((s.y - s.height / 2.f + 4.5f) / 30.f) * 30.f);
        }
        long last = static_cast<long>(std::floor((s.x + std::max(390.f, m_vx * 1.1f)) / 30.f));

        for (; m_wallCol <= last; m_wallCol++) {
            float cx = static_cast<float>(m_wallCol) * 30.f + 15.f;
            Mode mode = modeAt(cx);
            int rows = corridorRows(mode);
            if (isFlying(mode)) {
                float target = std::max(0.f, std::round((m_ys - rows * 15.f) / 30.f) * 30.f);
                // Пол плавно следует за игроком, не больше блока за четыре столбца
                if (m_wallCol % 4 == 0) {
                    if (target > m_floor) m_floor += 30.f;
                    else if (target < m_floor) m_floor -= 30.f;
                }
            }
            float floorTop = m_floor;
            float ceilBottom = m_floor + rows * 30.f;
            m_corr[m_wallCol] = { floorTop, ceilBottom };

            for (int r = 0; r < 2; r++) {
                float y = floorTop - 15.f - 30.f * r;
                if (y < 0.f) break;
                hazards.push_back({ BLOCK, cx, y, false });
                m_wallsPlaced++;
            }
            for (int r = 0; r < 2; r++) {
                hazards.push_back({ BLOCK, cx, ceilBottom + 15.f + 30.f * r, false });
                m_wallsPlaced++;
            }
        }
    }

    // Страховка: не даёт летающему режиму уйти к стене между долями
    void Director::guard(Sample const& s, std::vector<Command>& commands) {
        auto it = m_corr.find(static_cast<long>(std::floor(s.x / 30.f)));
        if (it == m_corr.end()) return;
        float center = (it->second.first + it->second.second) / 2.f;
        float limit = (it->second.second - it->second.first) / 2.f * 0.42f;
        float y = s.y + 0.18f * m_vy;
        switch (s.mode) {
            case Mode::Ship:
            case Mode::Wave:
                if (y > center + limit) release(commands);
                else if (y < center - limit) press(commands);
                break;
            case Mode::Ufo:
                if (y < center - limit && !m_holding && s.time - m_lastTap > 0.1) {
                    press(commands);
                    m_releaseAt = s.time + 0.04;
                    m_lastTap = s.time;
                }
                break;
            default:
                break;
        }
    }
}
