#ifndef __TRAFFIC_H__
#define __TRAFFIC_H__

#include <map>

struct Vehicle {
    String line;
    String towards;
    String remark;
    int countdown;
    bool is_barrier_free;
    bool has_folding_ramp;
    bool is_cancelled;
    bool is_airport;
};

struct TrafficInfo {
    String title;
    String description;
    std::vector<String> related_lines;

    bool hasRelatedLine(const String& line) const {
        for (const auto& rl : related_lines) {
            if (rl == line) {
                return true;
            }
        }
        return false;
    }

    String GetFullString() const {
        if (title.length() && description.length()){
            return title + " - " + description;
        } else if (title.length()){
            return title;
        } else if (description.length()){
            return description;
        } else {
            return "";
        }
    }

};

struct Monitor {
    String line;                      // Line name 2, 72, D etc.
    String stop;                      // Stop name Himmelmutterweg.
    String towards;                   // Tram directions.
    bool is_barrier_free;
    struct TrafficInfo traffic_info;  // Line alarm
    std::vector<Vehicle> vehicles;

    String GetFullDirection() const {
        return stop + " - " + towards;
    }

  };

class TraficManager {
    private:
        std::vector<Monitor> all_trafic_set;
        SemaphoreHandle_t internal_mutex;

        explicit TraficManager();

    public:
        static TraficManager& getInstance();

        // Delete copy constructor and assignment operator
        TraficManager(const TraficManager&) = delete;
        void operator=(const TraficManager&) = delete;

        BaseType_t acquire();

        void release();

        bool has_data();

        void update(const std::vector<Monitor>& vec);

        void updateScreen();

        void DrawTraficOnScreen(const std::vector<Monitor>& departures, int cnt_rows, int cnt_text_lines);
};

// Sort single-departure monitors by countdown and keep only the first MAX_DEPARTURES
void sortAndLimitDepartures(std::vector<Monitor>& monitors);

#endif//__TRAFFIC_H__