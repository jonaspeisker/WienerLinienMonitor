#ifndef __CFG_H__
#define __CFG_H__

#include <Preferences.h>
#include <time.h>
#include <vector>

// Wheelchair and airplane icons widen the destination and often make it scroll
#define DEFAULT_SHOW_ICONS (false)

#define PREF_LAYOUT ("LAYOUT")
#define PREF_SHOW_ICONS ("SHOW_ICONS")
#define PREF_RBL_FILTER ("RBL_FILTER")
#define PREF_RBL ("STOP_ID")
#define PREF_EVA_FILTER ("EVA_FILTER")
#define PREF_EVA ("EVA_NR")
#define PREF_ECO_STATE ("ECO_STATE")
#define PREF_BRIGHTNESS ("BRIGHTNESS")
#define PREF_ACTIVE_TIME ("ACTIVE_TIME")

#define NS_SETTINGS ("Settings")

// Departures kept per data update, enough to fill the layout with the most rows
#define MAX_DEPARTURES (6)
#define SOFT_RESET_TIME (5000)
#define HARD_RESET_TIME (30000)
#define ERROR_RESET_DELAY (10000)
#define REBOOT_INTERVAL_MS (86400000ULL)
#define BUTTON_DELAY (100)
#define DATA_UPDATE_DELAY (20000)
#define SCREEN_UPDATE_DELAY (10)
#define INSTRUCTION_FONT_SIZE (4)
#define SCROLLRATE (2)
#define DELAY_SCROLL (1000)
// Anything before this is an unsynchronised clock (2023-11-14)
#define CLOCK_SYNCED_EPOCH (1700000000)
// How often the active time window is checked
#define SCHEDULE_CHECK_DELAY (20000)

/**
 * @brief Split a comma separated line filter (e.g. "S2, S3") into entries without spaces.
 * Commas inside brackets do not split, so "S7(Flughafen,Wolfsthal)" stays one entry.
 */
std::vector<String> parse_line_filter(const String& value);

/**
 * @brief Check a line name against a parsed filter, spaces are ignored ("S 2" matches "S2").
 * @return true if the filter is empty or contains the line.
 */
bool line_matches_filter(const std::vector<String>& filters, const String& line);

/**
 * @brief Check a departure against a parsed filter with optional destinations, e.g. "S7(Flughafen,Wolfsthal), REX1".
 * An entry with destinations only matches if one of them is contained in the destination (case and spaces ignored).
 * @return true if the filter is empty or an entry matches.
 */
bool departure_matches_filter(const std::vector<String>& filters, const String& line, const String& towards);

/**
 * @brief A configured stop (RBL or EVA) with an optional minimum departure countdown.
 */
struct StopEntry {
    String id;
    int min_countdown; // Departures leaving in fewer minutes are hidden, 0 if not given
};

/**
 * @brief Parse a comma separated stop list with optional minimum countdowns, e.g. "1718(2), 1234".
 */
std::vector<StopEntry> parse_stop_list(const String& value);

/**
 * @brief Join the ids of a stop list without the minimum countdowns, e.g. "1718,1234".
 */
String stop_ids(const std::vector<StopEntry>& stops);

/**
 * @brief Get the minimum countdown of a stop.
 * @return The configured minimum, 0 if the stop is unknown or has none.
 */
int stop_min_countdown(const std::vector<StopEntry>& stops, const String& id);

/**
 * @brief A daily time window in full hours on selected weekdays.
 */
struct TimeWindow {
    uint8_t days;  // Bit per weekday, bit 0 = Sunday (like tm_wday)
    uint8_t start; // First hour, 0-23
    uint8_t end;   // Hour the window ends, 0-24, a window past midnight has end <= start
};

/**
 * @brief Parse active time windows, e.g. "Mo-Fr 6-10, Sa-Su 8-12" or "Mo,We,Fr 16-19".
 * Days are Mo Tu We Th Fr Sa Su, a time without days means every day. Invalid parts are skipped.
 */
std::vector<TimeWindow> parse_time_windows(const String& value);

/**
 * @brief Check a local time against parsed time windows.
 * @return true if the list is empty or a window contains the time.
 */
bool is_in_time_window(const std::vector<TimeWindow>& windows, const struct tm& now);

enum Layout {
   LAYOUT_COMPACT = 0,  // 6 rows: line, destination and countdown on one line
   LAYOUT_DETAILED,     // 3 rows: line and destination, stop or platform below
   LAYOUT_COUNT
};

/**
 * @brief Number of departures (rows) a layout shows.
 */
int layout_rows(Layout layout);

/**
 * @brief Number of text lines per row of a layout.
 */
int layout_text_lines(Layout layout);

enum EcoModeState {
   ECO_OFF = 0,
   ECO_ON,  // Eco mode was manually turned on
   ECO_AUTOMATIC_ON, // Eco mode was automatically turned on
};

class Configuration {
    private:
        Preferences db;
        Layout ram_layout;
        bool ram_show_icons;
        /* Wiener Linien Configuration */
        String ram_rbl_filter;
        String ram_rbl;
        /* OEBB Configuration */
        String ram_eva_filter;
        String ram_eva;
        /* Power Mode Configuration */
        EcoModeState ram_eco_state;
        double ram_brightness;
        String ram_active_time;

        static Layout verify_layout(int32_t value);

        explicit Configuration();
    public:
        static Configuration& getInstance();

        // Delete copy constructor and assignment operator
        Configuration(const Configuration&) = delete;
        void operator=(const Configuration&) = delete;

        
        void load();
        void clear();

        void begin(bool read_only = false);
        void end();

        void set_layout(Layout value);
        Layout get_layout();

        void set_show_icons(bool value);
        bool get_show_icons();

        void set_rbl_filter(const String& value);
        const String& get_rbl_filter();

        void set_rbl(const String& value);
        const String& get_rbl();

        void set_eva_filter(const String& value);
        const String& get_eva_filter();

        void set_eva(const String& value);
        const String& get_eva();

        void set_eco_mode_state(EcoModeState value);
        void set_eco_mode_state(int32_t value);
        EcoModeState get_eco_mode_state();

        void set_brightness(double value);
        double get_brightness();

        void set_active_time(const String& value);
        const String& get_active_time();
};

#endif // __CFG_H__