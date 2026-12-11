#include "config.h"
#include "screen.h"

std::vector<String> parse_line_filter(const String& value) {
    std::vector<String> filters;
    int pos = 0;
    while (pos < (int)value.length()) {
        // Split at the next comma outside of brackets
        int end = pos;
        int depth = 0;
        for (; end < (int)value.length(); ++end) {
            const char c = value[end];
            if (c == '(') {
                ++depth;
            } else if (c == ')' && depth > 0) {
                --depth;
            } else if (c == ',' && depth == 0) {
                break;
            }
        }
        String entry = value.substring(pos, end);
        entry.replace(" ", "");
        if (entry.length()) {
            filters.push_back(entry);
        }
        pos = end + 1;
    }
    return filters;
}

bool line_matches_filter(const std::vector<String>& filters, const String& line) {
    if (filters.empty()) {
        return true;
    }
    String normalised = line;
    normalised.replace(" ", "");
    for (const String& entry : filters) {
        if (entry == normalised) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Prepare an already normalised destination (see Screen::NormaliseText) for comparison: lower case, no spaces.
 */
static String fold_destination(const String& value) {
    String result = value;
    result.toLowerCase();
    // toLowerCase only handles ASCII, also lower the Latin-1 capitals (Ä, Ö, Ü, ...) except × (0xD7)
    for (int i = 0; i < (int)result.length(); ++i) {
        const uint8_t c = (uint8_t)result[i];
        if (c >= 0xC0 && c <= 0xDE && c != 0xD7) {
            result.setCharAt(i, (char)(c + 0x20));
        }
    }
    result.replace(" ", "");
    return result;
}

bool departure_matches_filter(const std::vector<String>& filters, const String& line, const String& towards) {
    if (filters.empty()) {
        return true;
    }
    String normalised_line = line;
    normalised_line.replace(" ", "");
    // towards is already normalised, the filter is UTF-8 from the config portal
    const String destination = fold_destination(towards);
    for (const String& entry : filters) {
        const int open = entry.indexOf('(');
        if (open == -1) {
            if (entry == normalised_line) {
                return true;
            }
            continue;
        }
        if (entry.substring(0, open) != normalised_line) {
            continue;
        }
        const int close = entry.lastIndexOf(')');
        const String list = close > open ? entry.substring(open + 1, close) : entry.substring(open + 1);
        int pos = 0;
        while (pos <= (int)list.length()) {
            int end = list.indexOf(',', pos);
            if (end == -1) {
                end = list.length();
            }
            const String wanted = fold_destination(Screen::NormaliseText(list.substring(pos, end)));
            if (wanted.length() && destination.indexOf(wanted) >= 0) {
                return true;
            }
            pos = end + 1;
        }
    }
    return false;
}

std::vector<StopEntry> parse_stop_list(const String& value) {
    std::vector<StopEntry> stops;
    for (const String& entry : parse_line_filter(value)) {
        StopEntry stop;
        stop.min_countdown = 0;
        int open = entry.indexOf('(');
        if (open == -1) {
            stop.id = entry;
        } else {
            stop.id = entry.substring(0, open);
            int close = entry.indexOf(')', open);
            String minutes = close == -1 ? entry.substring(open + 1) : entry.substring(open + 1, close);
            long parsed = minutes.toInt();
            stop.min_countdown = parsed > 0 ? static_cast<int>(parsed) : 0;
        }
        if (stop.id.length()) {
            stops.push_back(stop);
        }
    }
    return stops;
}

String stop_ids(const std::vector<StopEntry>& stops) {
    String ids;
    for (const StopEntry& stop : stops) {
        if (ids.length()) {
            ids += ',';
        }
        ids += stop.id;
    }
    return ids;
}

int stop_min_countdown(const std::vector<StopEntry>& stops, const String& id) {
    for (const StopEntry& stop : stops) {
        if (stop.id == id) {
            return stop.min_countdown;
        }
    }
    return 0;
}

/**
 * @brief Weekday index (0 = Sunday) of an English abbreviation, -1 if unknown.
 */
static int parse_weekday(String name) {
    static const char* const names[] = {"su", "mo", "tu", "we", "th", "fr", "sa"};
    name.toLowerCase();
    for (int i = 0; i < 7; ++i) {
        if (name == names[i]) {
            return i;
        }
    }
    return -1;
}

/**
 * @brief Parse a day token ("Mo" or "Mo-Fr", also wrapping like "Fr-Mo") into weekday bits, 0 if invalid.
 */
static uint8_t parse_day_token(const String& token) {
    const int dash = token.indexOf('-');
    const int first = parse_weekday(dash == -1 ? token : token.substring(0, dash));
    const int last = dash == -1 ? first : parse_weekday(token.substring(dash + 1));
    if (first < 0 || last < 0) {
        return 0;
    }
    uint8_t days = 0;
    for (int day = first; ; day = (day + 1) % 7) {
        days |= 1 << day;
        if (day == last) {
            break;
        }
    }
    return days;
}

/**
 * @brief Parse a full hour (digits only) in [0, max], -1 if invalid.
 */
static int parse_hour(const String& text, int max) {
    if (!text.length() || text.length() > 2) {
        return -1;
    }
    for (int i = 0; i < (int)text.length(); ++i) {
        if (!isdigit((unsigned char)text[i])) {
            return -1;
        }
    }
    const int hour = text.toInt();
    return hour <= max ? hour : -1;
}

std::vector<TimeWindow> parse_time_windows(const String& value) {
    std::vector<TimeWindow> windows;
    uint8_t days = 0;
    bool invalid_days = false;
    int pos = 0;
    while (pos < (int)value.length()) {
        // Tokens are separated by spaces and commas
        int end = pos;
        while (end < (int)value.length() && value[end] != ' ' && value[end] != ',') {
            ++end;
        }
        const String token = value.substring(pos, end);
        pos = end + 1;
        if (!token.length()) {
            continue;
        }
        if (!isdigit((unsigned char)token[0])) {
            // Days collect until a time range closes the window
            const uint8_t parsed = parse_day_token(token);
            if (!parsed) {
                Serial.printf("Active time: ignoring time with invalid days \"%s\"\n", token.c_str());
                invalid_days = true;
            }
            days |= parsed;
            continue;
        }
        const int dash = token.indexOf('-');
        const int start = dash == -1 ? -1 : parse_hour(token.substring(0, dash), 23);
        const int stop = dash == -1 ? -1 : parse_hour(token.substring(dash + 1), 24);
        if (start < 0 || stop < 0) {
            Serial.printf("Active time: ignoring invalid hours \"%s\"\n", token.c_str());
        } else if (!invalid_days) {
            TimeWindow window;
            window.days = days ? days : 0x7F; // No days means every day
            window.start = start;
            window.end = stop;
            windows.push_back(window);
        }
        days = 0;
        invalid_days = false;
    }
    return windows;
}

bool is_in_time_window(const std::vector<TimeWindow>& windows, const struct tm& now) {
    if (windows.empty()) {
        return true;
    }
    const int day = now.tm_wday;
    const int previous_day = (day + 6) % 7;
    const int hour = now.tm_hour;
    for (const TimeWindow& window : windows) {
        if (window.end > window.start) {
            if ((window.days & (1 << day)) && hour >= window.start && hour < window.end) {
                return true;
            }
        } else {
            // Past midnight, e.g. 22-2: the evening of a selected day and the morning after it
            if ((window.days & (1 << day)) && hour >= window.start) {
                return true;
            }
            if ((window.days & (1 << previous_day)) && hour < window.end) {
                return true;
            }
        }
    }
    return false;
}

int layout_rows(Layout layout) {
    return layout == LAYOUT_DETAILED ? 3 : 6;
}

int layout_text_lines(Layout layout) {
    return layout == LAYOUT_DETAILED ? 2 : 1;
}

Configuration::Configuration() : ram_layout(LAYOUT_COMPACT), ram_show_icons(DEFAULT_SHOW_ICONS), ram_eco_state(ECO_OFF), ram_brightness(100.0) {}

Configuration& Configuration::getInstance() {
    static Configuration instance;
    return instance;
}

void Configuration::load() {
    // Load values into ram
    this->begin(true);
    this->ram_layout = verify_layout(this->db.getInt(PREF_LAYOUT, LAYOUT_COMPACT));
    this->ram_show_icons = this->db.getBool(PREF_SHOW_ICONS, DEFAULT_SHOW_ICONS);
    this->ram_rbl = this->db.getString(PREF_RBL);
    this->ram_rbl_filter = this->db.getString(PREF_RBL_FILTER);
    this->ram_eva = this->db.getString(PREF_EVA);
    this->ram_eva_filter = this->db.getString(PREF_EVA_FILTER);
    this->ram_eco_state = static_cast<EcoModeState>(this->db.getInt(PREF_ECO_STATE, ECO_OFF));
    this->ram_brightness = this->db.getDouble(PREF_BRIGHTNESS, 100.0);
    this->ram_active_time = this->db.getString(PREF_ACTIVE_TIME);
    this->end();
}

void Configuration::clear() {
    this->begin();
    this->db.clear();
    this->end();
}

void Configuration::begin(bool read_only) {
    this->db.begin(NS_SETTINGS, read_only);
}

void Configuration::end() {
    this->db.end();
}

Layout Configuration::verify_layout(int32_t value) {
    if (value >= 0 && value < LAYOUT_COUNT) {
        return static_cast<Layout>(value);
    }
    return LAYOUT_COMPACT;
}

void Configuration::set_layout(Layout value) {
    this->ram_layout = verify_layout(value);
    this->begin();
    this->db.putInt(PREF_LAYOUT, static_cast<int32_t>(this->ram_layout));
    this->end();
}

Layout Configuration::get_layout() {
    return this->ram_layout;
}

void Configuration::set_show_icons(bool value) {
    this->ram_show_icons = value;
    this->begin();
    this->db.putBool(PREF_SHOW_ICONS, value);
    this->end();
}

bool Configuration::get_show_icons() {
    return this->ram_show_icons;
}

void Configuration::set_rbl_filter(const String& value) {
    this->ram_rbl_filter = value;
    this->ram_rbl_filter.trim();
    this->begin();
    this->db.putString(PREF_RBL_FILTER, this->ram_rbl_filter);
    this->end();
}

const String& Configuration::get_rbl_filter() {
    return this->ram_rbl_filter;
}

void Configuration::set_eva_filter(const String& value) {
    this->ram_eva_filter = value;
    this->ram_eva_filter.trim();
    this->begin();
    this->db.putString(PREF_EVA_FILTER, this->ram_eva_filter);
    this->end();
}

const String& Configuration::get_eva_filter() {
    return this->ram_eva_filter;
}

void Configuration::set_rbl(const String& value) {
    this->ram_rbl = value;
    this->ram_rbl.trim();
    this->begin();
    this->db.putString(PREF_RBL, this->ram_rbl);
    this->end();
}

const String& Configuration::get_rbl() {
    return this->ram_rbl;
}

void Configuration::set_eva(const String& value) {
    this->ram_eva = value;
    this->ram_eva.trim();
    this->begin();
    this->db.putString(PREF_EVA, this->ram_eva);
    this->end();
}

const String& Configuration::get_eva() {
    return this->ram_eva;
}

void Configuration::set_eco_mode_state(EcoModeState value) {
    this->ram_eco_state = value;
    this->begin();
    this->db.putInt(PREF_ECO_STATE, static_cast<int32_t>(value));
    this->end();
}

void Configuration::set_eco_mode_state(int32_t value) {
    this->ram_eco_state = static_cast<EcoModeState>(value);
    this->begin();
    this->db.putInt(PREF_ECO_STATE, value);
    this->end();
}

EcoModeState Configuration::get_eco_mode_state() {
    return this->ram_eco_state;
}

void Configuration::set_brightness(double value) {
    this->ram_brightness = value;
    this->begin();
    this->db.putDouble(PREF_BRIGHTNESS, value);
    this->end();
}

double Configuration::get_brightness() {
    return this->ram_brightness;
}

void Configuration::set_active_time(const String& value) {
    this->ram_active_time = value;
    this->ram_active_time.trim();
    this->begin();
    this->db.putString(PREF_ACTIVE_TIME, this->ram_active_time);
    this->end();
}

const String& Configuration::get_active_time() {
    return this->ram_active_time;
}
