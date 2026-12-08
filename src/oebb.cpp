#include <time.h>

#include "config.h"
#include "network_manager.h"
#include "oebb.h"
#include "screen.h"

// Anything before this is an unsynchronised clock (2023-11-14)
#define CLOCK_SYNCED_EPOCH 1700000000

/**
 * @brief Decode the HTML entities Scotty uses for non-ASCII characters (e.g. "M&#246;dling").
 * Umlauts are transliterated like Screen::ConvertGermanToLatin, other non-ASCII characters are dropped.
 */
static String decode_html(const String& input) {
    String output;
    output.reserve(input.length());
    for (int i = 0; i < input.length(); ++i) {
        if (input[i] == '&') {
            int semi = input.indexOf(';', i);
            if (semi > i && semi - i <= 8) {
                String entity = input.substring(i + 1, semi);
                long cp = -1;
                if (entity.startsWith("#x") || entity.startsWith("#X")) {
                    cp = strtol(entity.c_str() + 2, nullptr, 16);
                } else if (entity.startsWith("#")) {
                    cp = entity.substring(1).toInt();
                } else if (entity == "amp") {
                    cp = '&';
                } else if (entity == "quot") {
                    cp = '"';
                } else if (entity == "lt") {
                    cp = '<';
                } else if (entity == "gt") {
                    cp = '>';
                } else if (entity == "nbsp") {
                    cp = ' ';
                }
                if (cp >= 0) {
                    switch (cp) {
                        case 0xE4: output += "ae"; break;
                        case 0xC4: output += "AE"; break;
                        case 0xF6: output += "oe"; break;
                        case 0xD6: output += "OE"; break;
                        case 0xFC: output += "ue"; break;
                        case 0xDC: output += "UE"; break;
                        case 0xDF: output += "ss"; break;
                        case 0xA0: output += ' '; break;
                        case 0x200B: break; // zero width space
                        default:
                            if (cp >= 32 && cp < 127) {
                                output += (char)cp;
                            }
                            break;
                    }
                    i = semi;
                    continue;
                }
            }
        }
        output += input[i];
    }
    return output;
}

/**
 * @brief Remove spaces from a line name, Scotty returns "S 2" and "RJX 62".
 */
static String normalise_line(const char* line) {
    String result(line ? line : "");
    result.replace(" ", "");
    return result;
}

/**
 * @brief Convert Scotty's local date ("DD.MM.YYYY") and time ("HH:MM") to epoch seconds.
 * Requires the Vienna timezone to be configured (see configTzTime in main.cpp).
 */
static time_t parse_local_time(const char* date, const char* time_of_day) {
    struct tm t = {0};
    if (!date || !time_of_day ||
        sscanf(date, "%d.%d.%d", &t.tm_mday, &t.tm_mon, &t.tm_year) != 3 ||
        sscanf(time_of_day, "%d:%d", &t.tm_hour, &t.tm_min) != 2) {
        return 0;
    }
    t.tm_year -= 1900;
    t.tm_mon -= 1;
    t.tm_isdst = -1; // Let mktime figure out summer time
    return mktime(&t);
}

void OEBBDeparture::task_update(void *pvParameters) {
    OEBBDeparture* instance = (OEBBDeparture*)pvParameters;
    NetworkManager& network = NetworkManager::getInstance();
    Configuration& config = Configuration::getInstance();

    static JsonDocument filter;
    if (filter["journey"].isNull()) {
        filter["stationName"] = true;
        JsonObject filter_journey = filter["journey"].add<JsonObject>();
        filter_journey["ti"] = true;    // planned time
        filter_journey["da"] = true;    // planned date
        filter_journey["pr"] = true;    // line, e.g. "S 2"
        filter_journey["st"] = true;    // destination
        filter_journey["tr"] = true;    // track
        filter_journey["rt"] = true;    // real-time: status, dlt (time), dld (date); false if none
    }

    while (true) {
        // Wait for the timer (or setup()) to request an update
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        // Only one EVA is supported, strip the minimum countdown, e.g. "810027(5)" -> "810027"
        const std::vector<StopEntry> stops = parse_stop_list(config.get_eva());
        const String eva = stops.empty() ? String() : stops[0].id;
        if (!eva.length()) {
            continue;
        }
        if (network.acquire() != pdTRUE) {
            continue;
        }
        if (WiFi.status() != WL_CONNECTED) {
            Serial.println(F("Couldn't fetch OEBB data - WiFi not connected."));
            network.release();
            continue;
        }
        String url = URL_OEBB;
        url += "&productsFilter=" OEBB_PRODUCTS_FILTER;
        url += "&maxJourneys=" + String(OEBB_MAX_JOURNEYS);
        url += "&evaId=" + eva;
        Serial.printf("Fetching: %s\n", url.c_str());

        HTTPClient https;
        // Reuse the SSL client to avoid failures because of heap fragmentation
        https.begin(instance->secure_client, url);
        int http_code = https.GET();

        if (http_code == HTTP_CODE_OK) {
            // The response is JavaScript ("journeysObj = {...}"), parse from the first brace
            String payload = https.getString();
            int start = payload.indexOf('{');
            JsonDocument root;
            DeserializationError error = start < 0
                ? DeserializationError(DeserializationError::InvalidInput)
                : deserializeJson(
                    root, payload.c_str() + start,
                    DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(10)
                );
            payload = String(); // Free the raw response before building the monitors
            if (error) {
                Serial.printf("OEBB JSON parsing error: %s\n", error.c_str());
                if (error.code() == DeserializationError::Code::NoMemory) {
                    Serial.println(F("Not enough memory to deserialise the json from OEBB API"));
                    delay(ERROR_RESET_DELAY);
                    ESP.restart();
                }
            } else if (time(nullptr) < CLOCK_SYNCED_EPOCH) {
                Serial.println(F("OEBB update skipped - clock not synchronised."));
            } else if (xSemaphoreTake(instance->internal_mutex, portMAX_DELAY) == pdTRUE) {
                instance->monitors.clear();
                instance->fill_monitors_from_json(root);
                instance->monitors.shrink_to_fit();
                Serial.printf("Merged into %d OEBB monitors.\n", instance->monitors.size());
                xSemaphoreGive(instance->internal_mutex);
                // Notify data coordinator of data update
                if (instance->notification != nullptr) {
                    xTaskNotifyGive(instance->notification);
                }
            }
        } else {
            Serial.printf("OEBB HTTP Code: %d\n", http_code);
            // See WLDeparture: a refused SSL connection is caused by heap fragmentation, restart to reset the heap
            if (http_code == HTTPC_ERROR_CONNECTION_REFUSED) {
                ESP.restart();
            }
        }
        https.end();
        network.release();
    }
}

void OEBBDeparture::callback_timer_update(TimerHandle_t xTimer) {
    OEBBDeparture* instance = (OEBBDeparture*)pvTimerGetTimerID(xTimer);
    if (instance != nullptr && instance->handle_task_update != nullptr) {
        xTaskNotifyGive(instance->handle_task_update);
    }
}

void OEBBDeparture::fill_monitors_from_json(JsonDocument& root) {
    Configuration& config = Configuration::getInstance();
    const JsonArray journeys = root["journey"];
    if (journeys.isNull()) {
        // No departures in the requested window
        return;
    }
    const time_t now = time(nullptr);
    String station_name = decode_html(root["stationName"].as<String>());
    if (station_name.endsWith(" Bahnhof")) {
        station_name.remove(station_name.length() - strlen(" Bahnhof"));
    }

    const std::vector<String> filters = parse_line_filter(config.get_eva_filter());
    const std::vector<StopEntry> stops = parse_stop_list(config.get_eva());
    const int min_countdown = stops.empty() ? 0 : stops[0].min_countdown;

    Serial.printf("Received %d departures from OEBB API.\n", journeys.size());
    for (JsonObject journey : journeys) {
        String line_name = normalise_line(journey["pr"]);
        if (!line_name.length()) {
            continue;
        }
        if (!line_matches_filter(filters, line_name)) {
            continue;
        }

        // rt is false without real-time data, otherwise holds the status and the expected time
        JsonVariant rt = journey["rt"];
        const char* status = rt["status"];
        if (status && status[0]) {
            // Cancelled ("Ausfall") or similar
            continue;
        }
        const char* rt_time = rt["dlt"];
        const char* rt_date = rt["dld"];
        time_t departure;
        if (rt_time && rt_time[0]) {
            departure = parse_local_time((rt_date && rt_date[0]) ? rt_date : (const char*)journey["da"], rt_time);
        } else {
            departure = parse_local_time(journey["da"], journey["ti"]);
        }
        if (!departure) {
            continue;
        }
        const int countdown = static_cast<int>(difftime(departure, now) / 60);
        if (countdown < min_countdown) {
            // Already departed or too close to still be caught (min_countdown is never negative)
            continue;
        }

        String towards = decode_html(journey["st"].as<String>());
        String track = journey["tr"] | "";
        String stop = track.length() ? station_name + ": Platform " + track : station_name;

        Vehicle vehicle;
        vehicle.line = line_name;
        vehicle.towards = towards;
        vehicle.countdown = countdown;
        vehicle.is_barrier_free = false;
        vehicle.has_folding_ramp = false;
        vehicle.is_cancelled = false;
        vehicle.is_airport = towards.indexOf("Flughafen") >= 0;

        Monitor* monitor_p = findMonitor(this->monitors, line_name, stop);
        if (monitor_p) {
            // Monitor with line name and stop already exists -> different towards
            monitor_p->vehicles.push_back(vehicle);
        } else {
            Monitor monitor;
            monitor.line = line_name;
            monitor.stop = stop;
            monitor.towards = towards;
            monitor.is_barrier_free = false;
            monitor.vehicles.push_back(vehicle);
            this->monitors.push_back(monitor);
        }
    }
    for (auto& m : this->monitors) {
        // sort vehicles by departure time
        std::sort(
            m.vehicles.begin(), m.vehicles.end(),
            [](const Vehicle& a, const Vehicle& b) {
                return a.countdown < b.countdown;
            }
        );
    }
}

OEBBDeparture::OEBBDeparture() : internal_mutex(nullptr), handle_timer_update(nullptr), handle_task_update(nullptr), notification(nullptr) {
    this->internal_mutex = xSemaphoreCreateMutex();
    this->secure_client.setInsecure();
}

void OEBBDeparture::setup() {
    if (this->handle_task_update == nullptr) {
        BaseType_t status = xTaskCreatePinnedToCore(
            &task_update,
            "task_update_oebb",
            1024 * 24,
            this,
            2,
            &handle_task_update,
            APP_CPU_NUM
        );
        if (status != pdTRUE) {
            Serial.printf("Could not create update task for OEBB: %d\n", status);
            this->handle_task_update = nullptr;
            return;
        }
    }
    if (this->handle_timer_update == nullptr) {
        this->handle_timer_update = xTimerCreate(
            "timer_update_oebb",
            pdMS_TO_TICKS(DATA_UPDATE_DELAY),
            pdTRUE,
            (void*)this,
            &callback_timer_update
        );
        if (this->handle_timer_update != nullptr) {
            xTimerStart(this->handle_timer_update, 0);
        }
    }
    // Clear data of a previous station and update immediately (e.g. after a changed EVA)
    if (xSemaphoreTake(this->internal_mutex, portMAX_DELAY) == pdTRUE) {
        this->monitors.clear();
        xSemaphoreGive(this->internal_mutex);
    }
    xTaskNotifyGive(this->handle_task_update);
}

void OEBBDeparture::set_notification(TaskHandle_t task) {
    this->notification = task;
}

void OEBBDeparture::get_latest_snapshot(std::vector<Monitor>& data) {
    data.clear();
    // Lock briefly just to copy the internal vector
    if (xSemaphoreTake(this->internal_mutex, portMAX_DELAY) == pdTRUE) {
        data.insert(data.end(), this->monitors.begin(), this->monitors.end());
        xSemaphoreGive(this->internal_mutex);
    }
}
