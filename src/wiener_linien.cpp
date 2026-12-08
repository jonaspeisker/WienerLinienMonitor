#include "config.h"
#include "network_manager.h"
#include "screen.h"
#include "wiener_linien.h"

// Latin-1 letters are encoded as 0xC3 0x80-0xBF in UTF-8. Upper and lower case differ by 0x20 in the
// second byte (À-Þ <-> à-þ), except for × (0x97) / ÷ (0xB7). ß has no single-character capital.
static bool is_latin1_upper(uint8_t second) { return second >= 0x80 && second <= 0x9E && second != 0x97; }
static bool is_latin1_lower(uint8_t second) { return second >= 0xA0 && second <= 0xBE && second != 0xB7; }

String WLDeparture::fix_json(const String& word) {
    String new_word = Screen::NormaliseText(word);
    // Check if the input string contains spaces
    new_word.trim();
    if (new_word.length() > 1 && new_word.indexOf(' ') == -1 && new_word.indexOf('-') == -1) {
        // Convert the first letter to uppercase and all others to lowercase (UTF-8 aware)
        for (int i = 0; i < new_word.length(); i++) {
            const uint8_t c = (uint8_t)new_word[i];
            if (c == 0xC3 && i + 1 < new_word.length()) {
                const uint8_t second = (uint8_t)new_word[i + 1];
                if (i == 0 && is_latin1_lower(second)) {
                    new_word[i + 1] = (char)(second - 0x20);
                } else if (i > 0 && is_latin1_upper(second)) {
                    new_word[i + 1] = (char)(second + 0x20);
                }
                i++;
            } else if (c < 0x80) {
                new_word[i] = i == 0 ? toupper(c) : tolower(c);
            }
        }
    }
  return new_word;
}

void WLDeparture::task_update(void * pvParameters) {
    WLDeparture* instance = (WLDeparture*)pvParameters;
    NetworkManager& network = NetworkManager::getInstance();
    Configuration& config = Configuration::getInstance();
    // To filter the huge json WL is providing
    JsonDocument filter;
    {
        JsonObject filter_data = filter["data"].to<JsonObject>();

        JsonObject filter_monitors = filter_data["monitors"].add<JsonObject>();
        filter_monitors["locationStop"]["properties"]["title"] = true;
        filter_monitors["locationStop"]["properties"]["attributes"]["rbl"] = true;

        JsonObject filter_lines = filter_monitors["lines"].add<JsonObject>();
        filter_lines["name"] = true;
        filter_lines["towards"] = true;
        filter_lines["barrierFree"] = true;
        filter_lines["foldingRamp"] = true;
        filter_lines["trafficjam"] = true;

        JsonObject filter_departure = filter_lines["departures"]["departure"].add<JsonObject>();
        filter_departure["departureTime"]["countdown"] = true;

        JsonObject filter_vehicle = filter_departure["vehicle"].to<JsonObject>();
        filter_vehicle["name"] = true;
        filter_vehicle["towards"] = true;
        filter_vehicle["barrierFree"] = true;
        filter_vehicle["foldingRamp"] = true;
        filter_vehicle["trafficjam"] = true;

        JsonObject filter_trafficInfos = filter_data["trafficInfos"].add<JsonObject>();
        filter_trafficInfos["title"] = true;
        filter_trafficInfos["description"] = true;
        filter_trafficInfos["relatedLines"] = true;
    }    
    while(true) {
        // 1. SLEEP: Wait indefinitely for the Timer to notify this task
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if(network.acquire() == pdTRUE) {
            HTTPClient https;
            if (WiFi.status() != WL_CONNECTED) {
                Serial.println(F("Couldn't fetch data - WiFi not connected."));
                network.release();
                continue;
            }
            // Strip the minimum countdowns, e.g. "1718(2),1234" -> "1718,1234"
            const String rbl = stop_ids(parse_stop_list(config.get_rbl()));
            if(!rbl.length()){
                Serial.println(F("Couldn't fetch data - no RBL specified."));
                network.release();
                continue;
            }
            String url = URL_WIENER_LINIEN + rbl;
            Serial.printf("Fetching: %s\n", url.c_str());

            // Start the HTTP request, reuse the SSL connection to avoid failure because of heap fragmentation
            https.begin(instance->secure_client, url);
            int http_code = https.GET();

            // Check if the request was successful
            if (http_code == HTTP_CODE_OK) {
                JsonDocument root;
                // Read the whole body first, stream parsing fails for very large JSON
                DeserializationError error = deserializeJson(
                    root,
                    https.getString(),
                    DeserializationOption::Filter(filter),
                    DeserializationOption::NestingLimit(16)
                );
                if (error) {
                    Serial.printf("JSON parsing error: %s\n", error.c_str());
                    if (error.code() == DeserializationError::Code::NoMemory) {
                        // Not enough memory to parse - restarting
                        Serial.println(F("Not enough memory to deserialise the json from WienerLinien API"));
                        delay(ERROR_RESET_DELAY);
                        ESP.restart();
                    }
                } else if (xSemaphoreTake(instance->internal_mutex, portMAX_DELAY) == pdTRUE) {
                    instance->monitors.clear();
                    instance->fill_monitors_from_json(root);
                    xSemaphoreGive(instance->internal_mutex);
                    // Notify data coordinator of data update
                    if(instance->notification != nullptr){
                        xTaskNotifyGive(instance->notification);
                    } else {
                        Serial.println(F("Data update notification skipped."));
                    }
                    Serial.printf("Kept %d WL departures.\n", instance->monitors.size());
                }
            } else {
                Serial.printf("HTTP Code: %d\n", http_code);
                // Currently the software causes a lot of heap fragmentation
                // This causes the SSL connection to fail, because it needs a lot of continuous RAM 
                // To fix this the original software defined a reboot interval
                // If SSL fails, the connection will be refused
                if (http_code == HTTPC_ERROR_CONNECTION_REFUSED){
                    // We restart to reset the heap
                    ESP.restart();
                }
            }
            https.end();
            network.release();
        }
    }
}

void WLDeparture::callback_timer_update(TimerHandle_t xTimer) {
    // 3. Retrieve the 'this' pointer from the Timer ID
    WLDeparture* instance = (WLDeparture*)pvTimerGetTimerID(xTimer);
    if (instance != nullptr && instance->handle_task_update != nullptr) {
        xTaskNotifyGive(instance->handle_task_update);
    }
}

void WLDeparture::fill_monitors_from_json(JsonDocument& root) {
    if (root["data"].isNull()) return;
    Configuration& config = Configuration::getInstance();
    const JsonObject data = root["data"];
    std::vector<TrafficInfo> traffic_infos;
    const JsonArray json_traffic_infos = data["trafficInfos"];
    if (!json_traffic_infos.isNull()) {
        for (const auto& json_traffic_info : json_traffic_infos) {
            struct TrafficInfo traffic_info;
            const JsonVariant json_title = json_traffic_info["title"];
            if (!json_title.isNull()) {
                traffic_info.title = Screen::NormaliseText(json_title.as<String>());
            }
            const JsonVariant json_description = json_traffic_info["description"];
            if (!json_description.isNull()) {
                traffic_info.description = Screen::NormaliseText(json_description.as<String>());
            }
            const JsonArray related_lines = json_traffic_info["relatedLines"];
            for (const auto& related_line : related_lines) {
                traffic_info.related_lines.push_back(related_line.as<String>());
            }
            traffic_infos.push_back(traffic_info);
        }
    }

    const JsonArray json_monitors = data["monitors"];
    Serial.printf("Received %d monitors from WienerLinien API.\n", json_monitors.size());
    if (!json_monitors.isNull()) {
        const std::vector<String> filters = parse_line_filter(config.get_rbl_filter());
        const std::vector<StopEntry> stops = parse_stop_list(config.get_rbl());
        for (const auto& json_monitor : json_monitors) {
            const JsonArray json_lines = json_monitor["lines"];
            const JsonObject json_stop = json_monitor["locationStop"]["properties"];
            String stop_name = Screen::NormaliseText(json_stop["title"].as<String>());
            const int min_countdown = stop_min_countdown(stops, json_stop["attributes"]["rbl"].as<String>());
            for (const auto& json_line : json_lines) {
                String line_name = json_line["name"].as<String>();
                if(!line_matches_filter(filters, line_name)){
                    continue;
                }
                String line_towards = fix_json(json_line["towards"].as<String>());
                bool line_barrierfree = json_line["barrierFree"].as<bool>();
                const TrafficInfo* line_info = nullptr;
                for (const auto& info : traffic_infos) {
                    if (info.hasRelatedLine(line_name)) {
                        line_info = &info;
                        break;
                    }
                }

                const JsonVariant json_departure = json_line["departures"]["departure"];
                if (json_departure.is<JsonArray>()) {
                    int line_departures = 0;
                    for (const auto& departure : json_departure.as<JsonArray>()) {
                        if (line_departures >= MAX_DEPARTURES) {
                            // Departures are chronological, later ones can't make it into the overall limit
                            break;
                        }
                        const JsonObject departureTime = departure["departureTime"];
                        if (!departureTime.isNull()) {
                            Vehicle vehicle;
                            vehicle.is_cancelled = false;
                            vehicle.is_airport = false;
                            vehicle.countdown = departureTime["countdown"].as<int>();
                            if (vehicle.countdown < min_countdown) {
                                // Too close to still be caught from this stop
                                continue;
                            }
                            const JsonObject json_vehicle = departure["vehicle"];
                            if (!json_vehicle.isNull()) {
                                vehicle.line = json_vehicle["name"].as<String>();
                                vehicle.towards = fix_json(json_vehicle["towards"].as<String>());
                                vehicle.is_barrier_free = json_vehicle["barrierFree"].as<bool>();
                                vehicle.has_folding_ramp = json_vehicle["foldingRamp"].as<bool>();
                            } else {
                                // take information in upper lavel
                                vehicle.line = line_name;
                                vehicle.towards = line_towards;
                                vehicle.is_barrier_free = line_barrierfree;
                                vehicle.has_folding_ramp = false;
                            }
                            // Every departure gets its own monitor (one row on screen)
                            Monitor monitor;
                            monitor.line = line_name;
                            monitor.stop = stop_name;
                            monitor.towards = vehicle.towards;
                            monitor.is_barrier_free = vehicle.is_barrier_free;
                            if (line_info) {
                                monitor.traffic_info = *line_info;
                            }
                            monitor.vehicles.push_back(vehicle);
                            this->monitors.push_back(std::move(monitor));
                            line_departures++;
                        }
                    }
                }
                // Trim after every line to keep the heap usage bounded
                sortAndLimitDepartures(this->monitors);
            }
        }
    }
}

WLDeparture::WLDeparture() : internal_mutex(nullptr), handle_timer_update(nullptr), handle_task_update(nullptr), notification(nullptr){
    this->internal_mutex = xSemaphoreCreateMutex();
    this->secure_client.setInsecure();
}

void WLDeparture::setup(){
    if (this->handle_task_update == nullptr) {
        BaseType_t status = xTaskCreatePinnedToCore(
            &task_update,
            "task_update_wl",
            1024 * 24,
            this,
            2,
            &handle_task_update,
            APP_CPU_NUM
        );
        if(status != pdTRUE){
            Serial.printf("Could not create update task for WienerLinien: %d\n", status);
            this->handle_task_update = nullptr;
            return;
        }
    }
    if (this->handle_timer_update == nullptr) {
        this->handle_timer_update = xTimerCreate(
            "timer_update_wl",
            pdMS_TO_TICKS(DATA_UPDATE_DELAY),
            pdTRUE,
            (void*)this,
            &callback_timer_update
        );
        if (this->handle_timer_update != nullptr) {
            xTimerStart(this->handle_timer_update, 0);
        }
    }
    // Clear data of a previous RBL and update immediately (e.g. after a changed configuration)
    if (xSemaphoreTake(this->internal_mutex, portMAX_DELAY) == pdTRUE) {
        this->monitors.clear();
        xSemaphoreGive(this->internal_mutex);
    }
    xTaskNotifyGive(this->handle_task_update);
}

void WLDeparture::set_notification(TaskHandle_t task){
    this->notification = task;
}

void WLDeparture::get_latest_snapshot(std::vector<Monitor>& data){
    data.clear();
    // Lock briefly just to copy the internal vector
    if (xSemaphoreTake(this->internal_mutex, portMAX_DELAY) == pdTRUE) {
        data.insert(data.end(), this->monitors.begin(), this->monitors.end());
        xSemaphoreGive(this->internal_mutex);
    }
}
