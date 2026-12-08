#include "config.h"
#include "screen.h"
#include "traffic.h"

TraficManager& TraficManager::getInstance() {
    static TraficManager instance;
    return instance;
}

TraficManager::TraficManager() {
    this->internal_mutex = xSemaphoreCreateMutex();
}

void sortAndLimitDepartures(std::vector<Monitor>& monitors) {
    std::stable_sort(
        monitors.begin(), monitors.end(),
        [](const Monitor& a, const Monitor& b) {
            return a.vehicles[0].countdown < b.vehicles[0].countdown;
        }
    );
    if (monitors.size() > MAX_DEPARTURES) {
        monitors.resize(MAX_DEPARTURES);
    }
}

BaseType_t TraficManager::acquire(){
    return xSemaphoreTake(this->internal_mutex, portMAX_DELAY);
}

void TraficManager::release(){
    xSemaphoreGive(this->internal_mutex);
}

bool TraficManager::has_data() {
  return !all_trafic_set.empty();
}

void TraficManager::update(const std::vector<Monitor>& vec) {
    if (vec.size() > 0){
        Serial.printf("Updating data with %d monitors:\n", vec.size());
        for (auto& monitor : vec) {
            Serial.printf("  Monitor for %s towards %s.\n", monitor.line.c_str(), monitor.towards.c_str());
        }
    }
    all_trafic_set = vec;
}

void TraficManager::updateScreen() {
    Screen& screen = Screen::getInstance();
    Configuration& config = Configuration::getInstance();
    if (!this->has_data()) {
        screen.DrawCenteredText("No Real-Time information available.");
        return;
    }
    const Layout layout = config.get_layout();
    const int cnt_rows = layout_rows(layout);
    const int cnt_text_lines = layout_text_lines(layout);
    screen.SetLayout(cnt_rows, cnt_text_lines);

    // Departures are sorted by countdown, show the soonest ones that fit
    const size_t cnt_shown = std::min(all_trafic_set.size(), static_cast<size_t>(cnt_rows));
    std::vector<Monitor> shown(all_trafic_set.begin(), all_trafic_set.begin() + cnt_shown);
    DrawTraficOnScreen(shown, cnt_rows, cnt_text_lines);
}

void TraficManager::DrawTraficOnScreen(const std::vector<Monitor>& departures, int cnt_rows, int cnt_text_lines) {
    Screen& screen = Screen::getInstance();
    Configuration& config = Configuration::getInstance();
    const bool show_icons = config.get_show_icons();
    std::vector<ScreenEntity> vec_screen_entity;
    vec_screen_entity.reserve(cnt_rows);

    for (int i = 0; i < cnt_rows; ++i) {
        // Rows without a departure stay empty, which clears what was drawn there before
        ScreenEntity entity;
        entity.lines.assign(cnt_text_lines, String());
        entity.is_barrier_free = false;
        entity.has_folding_ramp = false;
        entity.is_airport = false;

        if (i < static_cast<int>(departures.size())) {
            const Monitor& monitor = departures[i];
            const bool has_traffic_info = monitor.traffic_info.description.length() > 0;
            String destination;

            if (!monitor.vehicles.empty()) {
                const Vehicle& vehicle = monitor.vehicles[0];
                entity.right_txt = vehicle.line;
                if (vehicle.countdown <= 0) {
                    entity.left_txt = ((millis() / 1000) % 2) ? String("◱") : String("◳");
                } else {
                    entity.left_txt = String(vehicle.countdown, DEC);
                }
                entity.is_barrier_free = vehicle.is_barrier_free;
                entity.has_folding_ramp = vehicle.has_folding_ramp;
                entity.is_airport = vehicle.is_airport;
                destination = vehicle.towards;
            } else {
                entity.right_txt = monitor.line;
                entity.is_barrier_free = monitor.is_barrier_free;
                destination = monitor.towards;
            }

            if (has_traffic_info) {
                destination += " - " + monitor.traffic_info.GetFullString();
            }
            entity.lines[0] = destination;
            if (cnt_text_lines > 1) {
                // Stop name for Wiener Linien, platform ("Gleis 1") for ÖBB
                entity.lines[1] = monitor.stop;
            }
            if (!show_icons) {
                entity.is_barrier_free = false;
                entity.has_folding_ramp = false;
                entity.is_airport = false;
            }
        }
        vec_screen_entity.push_back(entity);
    }
    screen.SetRows(vec_screen_entity);
}
