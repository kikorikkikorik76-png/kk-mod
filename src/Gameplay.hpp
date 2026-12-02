#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <vector>

// Логика построения геймплея. Не зависит от игры, поэтому проверяется отдельно.
// Единицы как в игре: 30 единиц это один блок, время в секундах.
namespace gp {
    enum class Mode { Cube, Ship, Ball, Ufo, Wave, Robot, Spider, Swing };
    constexpr int MODE_COUNT = 8;

    constexpr int BLOCK = 1;
    constexpr int SPIKE = 8;
    constexpr int MINI_PORTAL = 101;
    constexpr int BIG_PORTAL = 99;
    constexpr std::array<int, 5> SPEED_PORTALS = { 200, 201, 202, 203, 1334 };
    // Скорость игрока в единицах в секунду: 0.5x, 1x, 2x, 3x, 4x
    constexpr std::array<float, 5> SPEED_UNITS = { 251.16f, 311.58f, 387.42f, 468.0f, 576.0f };

    bool isFlying(Mode mode);
    int portalId(Mode mode);

    struct Settings {
        // 0 (Easy) ... 9 (Extreme Demon)
        int difficulty = 3;
        double bpm = 120.0;
        // Сдвиг сетки долей относительно начала уровня, секунды
        double offset = 0.0;
        std::array<bool, MODE_COUNT> modes = { true, true, true, true, true, true, true, false };
        bool speeds = true;
        bool sizes = true;
        unsigned seed = 1;
    };

    // Состояние игрока на одном кадре
    struct Sample {
        double time = 0.0;
        float x = 0.f;
        float y = 0.f;
        float width = 30.f;
        float height = 30.f;
        Mode mode = Mode::Cube;
        bool mini = false;
        bool onGround = false;
        bool upsideDown = false;
    };

    struct Command {
        enum class Type { Press, Release, Portal, RemovePortal };
        Type type = Type::Press;
        // Для портала: номер объекта и центр
        int id = 0;
        float x = 0.f;
        float y = 0.f;
        // Для портала и его удаления
        int handle = 0;
    };

    struct Hazard {
        int id = 0;
        float x = 0.f;
        float y = 0.f;
        bool flipY = false;
    };

    class Director {
    public:
        explicit Director(Settings const& settings);

        // Вызывается каждый кадр: возвращает нажатия, порталы и препятствия для уже пройденного пути
        void update(Sample const& s, std::vector<Command>& commands, std::vector<Hazard>& hazards);
        // Достраивает всё оставшееся после конца плейтеста
        void finish(std::vector<Hazard>& hazards);

        int portalsPlaced() const { return m_portalsPlaced; }
        int portalsRemoved() const { return m_portalsRemoved; }
        int hazardsPlaced() const { return m_hazardsPlaced; }
        int presses() const { return m_presses; }
        int wallsPlaced() const { return m_wallsPlaced; }

    private:
        struct Seg {
            float floor = 1e9f;
            float ceil = -1e9f;
            Mode mode = Mode::Cube;
        };
        struct PortalRec {
            int handle;
            // 0 режим, 1 скорость, 2 размер
            int kind;
            int value;
            float x;
            bool checked;
        };
        struct Col {
            long index;
            int seg;
            Mode mode;
            float floorBase;
            float ceilBase;
            int floorRows;
            int ceilRows;
            bool spike;
            long window;
        };

        void press(std::vector<Command>& commands);
        void release(std::vector<Command>& commands);
        void control(Sample const& s, std::vector<Command>& commands);
        void act(Sample const& s, double eventTime, std::vector<Command>& commands);
        void holdLevel(Sample const& s, std::vector<Command>& commands);
        bool schedule(Sample const& s, std::vector<Command>& commands);
        void checkPortals(Sample const& s, std::vector<Command>& commands);
        void processColumns(bool all, std::vector<Hazard>& hazards);
        void processColumn(long index, std::vector<Hazard>& hazards);
        void flush(std::vector<Col>& run, bool ceiling, std::vector<Hazard>& hazards);
        double segmentLength();
        void walls(Sample const& s, std::vector<Hazard>& hazards);
        void guard(Sample const& s, std::vector<Command>& commands);
        Mode modeAt(float x) const;
        int corridorRows(Mode mode) const;

        Settings m_s;
        struct Params {
            double margin;
            double density;
            int subdiv;
            int maxGroup;
            int hmax;
            double empty;
            double spike;
            int segMin;
            int segMax;
        } m_p;
        std::uint64_t m_rng;
        double m_period = 0.5;
        double m_warmup = 2.0;

        std::vector<Sample> m_hist;
        std::vector<int> m_seg;
        std::vector<Seg> m_segs;
        float m_vx = 311.58f;
        float m_vy = 0.f;
        double m_stuck = 0.0;

        // Нажатия
        Mode m_mode = Mode::Cube;
        bool m_holding = false;
        double m_releaseAt = -1.0;
        double m_lastTap = -10.0;
        double m_lastToggle = -10.0;
        double m_nextEvent = 0.0;
        double m_t0 = 0.0;
        float m_x0 = 0.f;

        // Порталы
        double m_nextTransition = 0.0;
        float m_settleX = -1.f;
        float m_settleY = 0.f;
        std::vector<PortalRec> m_portals;
        std::vector<std::pair<float, float>> m_forbidden;
        int m_nextHandle = 1;

        // Препятствия
        long m_nextCol = 0;
        bool m_colInit = false;
        std::vector<Col> m_floorRun;
        std::vector<Col> m_ceilRun;
        long m_winCols = 8;

        // Коридор: пол и потолок для каждого столбца, ставится заранее перед игроком
        std::map<long, std::pair<float, float>> m_corr;
        bool m_wallInit = false;
        long m_wallCol = 0;
        float m_floor = 0.f;
        float m_ys = 0.f;
        int m_wallsPlaced = 0;

        int m_portalsPlaced = 0;
        int m_portalsRemoved = 0;
        int m_hazardsPlaced = 0;
        int m_presses = 0;
    };
}
