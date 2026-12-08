#ifndef __CFG_H__
#define __CFG_H__

#include <Preferences.h>
#include <vector>

#define TEXT_ROWS_PER_MONITOR 2

#define DEFAULT_NUMBER_LINES (2)
#define LIMIT_MIN_NUMBER_LINES (1)
#define LIMIT_MAX_NUMBER_LINES (3)

#define PREF_NUM_LINES ("SCREEN_LINES")
#define PREF_RBL_FILTER ("RBL_FILTER")
#define PREF_RBL ("STOP_ID")
#define PREF_EVA_FILTER ("EVA_FILTER")
#define PREF_EVA ("EVA_NR")
#define PREF_ECO_MODE ("ECO_MODE")
#define PREF_ECO_STATE ("ECO_STATE")
#define PREF_BRIGHTNESS ("BRIGHTNESS")

#define NS_SETTINGS ("Settings")

#define NUMBER_COUNTDOWNS (2)
// Each departure is its own row. Pages rotate within DATA_UPDATE_DELAY, so cap the total for a readable page time
#define MAX_DEPARTURES (12)
#define SOFT_RESET_TIME (5000)
#define HARD_RESET_TIME (30000)
#define ERROR_RESET_DELAY (10000)
#define REBOOT_INTERVAL_MS (86400000ULL)
#define BUTTON_DELAY (100)
#define DATA_UPDATE_DELAY (20000)
#define SCREEN_UPDATE_DELAY (10)
#define ADDITIONAL_COUNTDOWN_DELAY (50)
#define INSTRUCTION_FONT_SIZE (4)
#define SCROLLRATE (2)
#define DELAY_SCROLL (1000)

/**
 * @brief Split a comma separated line filter (e.g. "S2, S3") into entries without spaces.
 */
std::vector<String> parse_line_filter(const String& value);

/**
 * @brief Check a line name against a parsed filter, spaces are ignored ("S 2" matches "S2").
 * @return true if the filter is empty or contains the line.
 */
bool line_matches_filter(const std::vector<String>& filters, const String& line);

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

enum EcoMode {
   NO_ECO = 0,
   ECO_LIGHT,  // display OFF
   ECO_MEDIUM, // display OFF + task suspend and reduced CPU
   ECO_HEAVY   // display OFF + task suspend and reduced CPU + WiFi OFF
};

enum EcoModeState {
   ECO_OFF = 0,
   ECO_ON,  // Eco mode was manually turned on
   ECO_AUTOMATIC_ON, // Eco mode was automatically turned on
};

class Configuration {
    private:
        Preferences db;
        int32_t ram_number_lines;
        /* Wiener Linien Configuration */
        String ram_rbl_filter;
        String ram_rbl;
        /* OEBB Configuration */
        String ram_eva_filter;
        String ram_eva;
        /* Power Mode Configuration */
        EcoMode ram_eco_mode;
        EcoModeState ram_eco_state;
        double ram_brightness;

        static int32_t verify_number_lines(int32_t count);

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

        void set_number_lines(int32_t value);
        int32_t get_number_lines();

        void set_rbl_filter(const String& value);
        const String& get_rbl_filter();

        void set_rbl(const String& value);
        const String& get_rbl();

        void set_eva_filter(const String& value);
        const String& get_eva_filter();

        void set_eva(const String& value);
        const String& get_eva();

        void set_eco_mode(EcoMode value);
        void set_eco_mode(int32_t value);
        EcoMode get_eco_mode();

        void set_eco_mode_state(EcoModeState value);
        void set_eco_mode_state(int32_t value);
        EcoModeState get_eco_mode_state();

        void set_brightness(double value);
        double get_brightness();
};

#endif // __CFG_H__