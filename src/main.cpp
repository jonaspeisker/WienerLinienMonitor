#include <esp_task_wdt.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <limits>
#include <WiFiManager.h>  // by tzapu 2.0.16

#include "colors.h"
#include "config.h"
#include "oebb.h"
#include "power_manager.h"
#include "resources.h"
#include "screen.h"
#include "traffic.h"
#include "user_button.h"
#include "wiener_linien.h"

#define DEBUG
#undef DEBUG

/* Function Declarations */
void task_data_coordinator(void* pvParameters);
void task_screen_update(void* pvParameters);
void task_schedule(void* pvParameters);

void action_dim();
void action_eco_mode(unsigned long time_pressed);
void action_reset(unsigned long time_pressed);
void action_switch_layout();
void action_reconfigure();

void activate_eco_mode(EcoModeState state = ECO_ON);
void deactivate_eco_mode();
void on_reconfigured();

/* Global Variables */
ButtonTaskConfig button_1_cfg;
ButtonTaskConfig button_2_cfg;

WLDeparture wl_departure = WLDeparture();
OEBBDeparture oebb_departure = OEBBDeparture();

/* Task Functions */

void task_data_coordinator(void* pvParameters) {
    TraficManager& traffic_manager = TraficManager::getInstance();
    Configuration& config = Configuration::getInstance();
    PowerManager& pm = PowerManager::getInstance();
    static std::vector<Monitor> combined_data;
    static std::vector<Monitor> wl_data;
    static std::vector<Monitor> oebb_data;
    static uint32_t no_data_counter = 0;

    combined_data.reserve(2 * MAX_DEPARTURES);
    wl_data.reserve(MAX_DEPARTURES);
    oebb_data.reserve(MAX_DEPARTURES);

    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        // Notification of new data received -> clear old data
        combined_data.clear();

        // Fetch the latest data, only if RBL/EVA are configured
        if(config.get_rbl().length()) {
            wl_departure.get_latest_snapshot(wl_data);
            combined_data.insert(combined_data.end(), wl_data.begin(), wl_data.end());
        }
        if(config.get_eva().length()) {
            oebb_departure.get_latest_snapshot(oebb_data);
            combined_data.insert(combined_data.end(), oebb_data.begin(), oebb_data.end());
        }
        // Interleave WL and OEBB departures by countdown and keep the soonest ones
        sortAndLimitDepartures(combined_data);
        
        if (combined_data.size() > 0) {
            if(traffic_manager.acquire() == pdTRUE){
                if (no_data_counter){
                    if(no_data_counter >= 3 && !pm.is_eco_active()){
                        pm.get_tft().fillScreen(COLOR_BG);
                        pm.backlight_on(config.get_brightness());
                    }
                    no_data_counter = 0;
                }
                traffic_manager.update(combined_data);
                traffic_manager.release();
            }
            Serial.printf("[Master] Combined Update: %d monitors total.\n", combined_data.size());
        } else {
            no_data_counter += 1;
            if(no_data_counter == 3){
                if(traffic_manager.acquire() == pdTRUE){
                    pm.get_tft().fillScreen(COLOR_BG);
                    traffic_manager.update(combined_data);
                    traffic_manager.release();
                    if (!pm.is_eco_active()){
                        pm.backlight_on(15.0);
                    }
                }
            }
        }
    }
}

void task_screen_update(void* pvParameters) {
    PowerManager& instance = PowerManager::getInstance();
    TraficManager& traffic_manager = TraficManager::getInstance();
    Screen& screen = Screen::getInstance();
    while (true) {
        if(!instance.is_portal_active()) {
            //Only draw if the config protal is not active
            if(traffic_manager.acquire() == pdTRUE){
                if(screen.acquire() == pdTRUE){
                    // TrafficManager handles the mutex internally
                    traffic_manager.updateScreen();
                    screen.release();
                }
                traffic_manager.release();
            }
        }
        vTaskDelay(pdMS_TO_TICKS(SCREEN_UPDATE_DELAY));
    }
}
/**
 * @brief Switch power save mode at the start and end of the active time windows.
 * Only the edges act, so a manual change with the button lasts until the next start or end.
 */
void task_schedule(void* pvParameters) {
    PowerManager& pm = PowerManager::getInstance();
    TraficManager& traffic_manager = TraficManager::getInstance();
    Configuration& config = Configuration::getInstance();
    bool has_baseline = false;
    bool was_in_window = true;
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(SCHEDULE_CHECK_DELAY));
        const time_t now = time(nullptr);
        if (now < CLOCK_SYNCED_EPOCH || pm.is_portal_active()) {
            continue;
        }
        struct tm local;
        localtime_r(&now, &local);
        // Parsed every time so changes from the config portal apply without a restart
        const bool in_window = is_in_time_window(parse_time_windows(config.get_active_time()), local);
        if (!has_baseline) {
            // No action after boot: the eco state is persisted and the device restarts daily
            has_baseline = true;
            was_in_window = in_window;
            continue;
        }
        if (in_window == was_in_window) {
            continue;
        }
        if (traffic_manager.acquire() != pdTRUE) {
            // Retry at the next check
            continue;
        }
        if (!in_window && config.get_eco_mode_state() == ECO_OFF) {
            Serial.println(F("Schedule: active time ended -> power save on"));
            activate_eco_mode(ECO_AUTOMATIC_ON);
        } else if (in_window && pm.is_eco_active()) {
            Serial.println(F("Schedule: active time started -> power save off"));
            deactivate_eco_mode();
        }
        traffic_manager.release();
        was_in_window = in_window;
    }
}

/* Button Action Callbacks */

void action_reset(unsigned long time_pressed){
    Configuration& config = Configuration::getInstance();
    WiFiManager wifi_manager;
    if (SOFT_RESET_TIME <= time_pressed && time_pressed < HARD_RESET_TIME) {
        wifi_manager.resetSettings();
        ESP.restart();
    } else if (time_pressed >= HARD_RESET_TIME){
        config.clear();
        wifi_manager.resetSettings();
        ESP.restart();
    }
}

void action_dim(){
    PowerManager& pm = PowerManager::getInstance();
    Configuration& config = Configuration::getInstance();
    double brightness = config.get_brightness();
    if (25.0 < brightness && brightness <= 100.0) {
        brightness -= 25.0;
        config.set_brightness(brightness);
        pm.backlight_dim(brightness, 300);
    } else if (brightness == 25.0 || brightness == 0.0) {
        brightness = 100.0;
        config.set_brightness(brightness);
        pm.backlight_dim(brightness, 300);
    }
}

void action_eco_mode(unsigned long time_pressed){
    TraficManager& traffic_manager = TraficManager::getInstance();
    Configuration& config = Configuration::getInstance();
    if (time_pressed >= 1000) {
        if(traffic_manager.acquire() == pdTRUE){
            switch (config.get_eco_mode_state())
            {
                case ECO_OFF:
                    config.set_brightness(0.0);
                    activate_eco_mode();
                    break;
                case ECO_ON:
                case ECO_AUTOMATIC_ON:
                    config.set_brightness(100.0);
                    deactivate_eco_mode();
                    break;
                default:
                    break;
            }
            traffic_manager.release();
        }
    }
}

void action_switch_layout(){
    Configuration& config = Configuration::getInstance();
    const int next = (static_cast<int>(config.get_layout()) + 1) % LAYOUT_COUNT;
    config.set_layout(static_cast<Layout>(next));
}

void action_reconfigure(){
    PowerManager& pm = PowerManager::getInstance();
    if(!pm.is_portal_active()){
        pm.notify_reconfiguration();
    } else{
        pm.deactivate_portal();
    }
}

void action_unused(){
    //Unused action
}

/* Config Portal Callback */

void on_reconfigured() {
    // RBL/EVA or filters may have changed: clear old data and fetch now
    wl_departure.setup();
    oebb_departure.setup();
}

/* Eco Mode State Transitions Functions */

void activate_eco_mode(EcoModeState state) {
    PowerManager& pm = PowerManager::getInstance();
    Configuration& config = Configuration::getInstance();
    pm.eco_mode_on();
    config.set_eco_mode_state(state);
}

/**
 * @brief Leave power save mode. The caller must hold the TraficManager lock.
 */
void deactivate_eco_mode() {
    PowerManager& pm = PowerManager::getInstance();
    Configuration& config = Configuration::getInstance();
    // Nothing was fetched while WiFi was off: drop the old departures before the screen resumes
    TraficManager::getInstance().update(std::vector<Monitor>());
    pm.eco_mode_off();
    config.set_eco_mode_state(ECO_OFF);
    // Fetch now instead of waiting for the next update interval
    wl_departure.setup();
    oebb_departure.setup();
}

/**
 * @brief Setup function for initializing the application.
 */
void setup() {
    //Loading the config
    Configuration& config = Configuration::getInstance();
    config.load();
    // Create the PowerManager + TrafficManager Instance
    PowerManager& pm = PowerManager::getInstance();
    TraficManager& tm = TraficManager::getInstance();
    // Initialize Serial communication
    Serial.begin(115200);

    // Check if PSRAM is available
    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);
    if(!(chip_info.features & CHIP_FEATURE_EMB_PSRAM)) {
        Serial.println(F("No embedded PSRAM available."));
    }
    uint32_t psram_size = ESP.getPsramSize();
    if(psram_size > 0){
        Serial.printf("PSRAM detected, total size: %d bytes\n", psram_size);
        if (!esp_spiram_is_initialized()) {
            Serial.println(F("PSRAM not initialised!"));
        }
    }

    Serial.println(F("Turning Bluetooth OFF..."));
    pm.bluetooth_stop();

    Serial.println(F("Init TFT..."));
    double brightness = config.get_brightness();
    // Start the screen with the specified brightness
    pm.begin(brightness);

    // Create a task for reading the reset button state
    uint8_t screen_rotation = pm.get_tft().getRotation();
    Serial.println(F("Init reset actions..."));
    button_2_cfg.config = &config;
    button_2_cfg.isr = &handle_button_2_interrupt;
    button_2_cfg.interrupt_handler_short = (screen_rotation == 1) ? &action_unused : &action_dim;
    button_2_cfg.interrupt_handler_long = (screen_rotation == 1) ? &action_reset : &action_eco_mode;
    button_2_cfg.interrupt_handler_double = (screen_rotation == 1) ? &action_reconfigure : &action_switch_layout;
    button_2_cfg.pin = GPIO_NUM_0;
    // button_2_cfg.pin = (screen_rotation == 1) ? GPIO_NUM_0 : GPIO_NUM_14;
    button_2_cfg.semaphore = xSemaphoreCreateBinary();
    BaseType_t status = xTaskCreatePinnedToCore(
        Button::action,
        "task_btn_1",
        (screen_rotation == 1) ? 1024 * 8 : 1024 * 16,
        static_cast<void*>(&button_2_cfg),
        1,
        NULL,
        PRO_CPU_NUM
    );
    if(status != pdTRUE){
        Serial.printf("Could not create button 2 task: %d\n", status);
    }

    // Enter Power Manager Setup (Configure WiFi, RBL, EVA, etc.)
    pm.setup();
    pm.set_reconfigure_callback(&on_reconfigured);

    //Sync with a time server
    TFT_eSPI& tft = pm.get_tft();
    tft.setCursor(0, 0, INSTRUCTION_FONT_SIZE);
    tft.setTextColor(COLOR_TEXT_YELLOW, COLOR_BG);
    tft.println(F("\n\n\nTime Synchronisation..."));
    // Vienna local time incl. summer time, ÖBB departure times are local
    configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.nist.gov");
    Serial.println(F("Waiting for NTP time sync..."));
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo)) {
        Serial.println(F("Failed to obtain time"));
    } else {
        Serial.println(F("Time synchronized!"));
    }

    // Check if WiFi is successfully connected
    if (WiFi.status() != WL_CONNECTED) {
        tft.fillScreen(COLOR_BG);
        tft.setCursor(0, 0, INSTRUCTION_FONT_SIZE);
        tft.setTextColor(COLOR_TEXT_YELLOW, COLOR_BG);
        tft.println("\n\n\nFailed to connect to WiFi...");
        delay(ERROR_RESET_DELAY);
        ESP.restart();  // Restart the ESP32
    }
    if (config.get_eco_mode_state() != ECO_OFF) {
        pm.eco_mode_on();
    }
    // Setup is finished, setup WienerLinien Timer
    wl_departure.setup();
    // Like WL independent of eco mode, fetches are skipped while WiFi is off
    oebb_departure.setup();

    // Configure User Buttons
    button_1_cfg.config = &config;
    button_1_cfg.isr = &handle_button_1_interrupt;
    button_1_cfg.interrupt_handler_short = (screen_rotation == 1) ? &action_dim : &action_unused;
    button_1_cfg.interrupt_handler_long = (screen_rotation == 1) ? &action_eco_mode : &action_reset;
    button_1_cfg.interrupt_handler_double = (screen_rotation == 1) ? &action_switch_layout : &action_reconfigure;
    button_1_cfg.pin = GPIO_NUM_14;
    // button_1_cfg.pin = (screen_rotation == 1) ? GPIO_NUM_14 : GPIO_NUM_0;
    button_1_cfg.semaphore = xSemaphoreCreateBinary();
    status = xTaskCreatePinnedToCore(
        Button::action,
        "task_btn_2",
        (screen_rotation == 1) ? 1024 * 16 : 1024 * 8,
        static_cast<void*>(&button_1_cfg),
        1,
        NULL,
        PRO_CPU_NUM
    );
    if(status != pdTRUE){
        Serial.printf("Could not create button 1 task: %d\n", status);
    }
    
    // Create tasks for data updating and screen updating
    TaskHandle_t data_coordinator;
    status = xTaskCreatePinnedToCore(task_data_coordinator, "task_data_update", 1024 * 16, NULL, 2, &data_coordinator, APP_CPU_NUM);
    if (status == pdPASS) {
        wl_departure.set_notification(data_coordinator);
        oebb_departure.set_notification(data_coordinator);
    } else {
        Serial.printf("Could not create data coordinator task: %d\n", status);
    }
    status = xTaskCreatePinnedToCore(task_schedule, "task_schedule", 1024 * 6, NULL, 1, NULL, APP_CPU_NUM);
    if (status != pdPASS) {
        Serial.printf("Could not create schedule task: %d\n", status);
    }
    pm.draw();
}

/**
 * @brief Main loop function (not actively used in this application).
 */
void loop() {
  // This loop is intentionally left empty since the application is task-based.
}
