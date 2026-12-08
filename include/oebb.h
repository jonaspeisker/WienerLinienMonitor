#ifndef __OEBB_H__
#define __OEBB_H__

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include "traffic.h"

// ÖBB Scotty (HAFAS) station board, the same unofficial endpoint the fahrplan.oebb.at liveticker uses.
// Without time/date parameters the board starts at the current time.
#define URL_OEBB "https://fahrplan.oebb.at/bin/stboard.exe/dn?L=vs_scotty.vs_liveticker&boardType=dep&outputMode=tickerDataOnly&start=yes"
// One bit per product class: long distance + regional trains (incl. rail replacement buses) and S-Bahn.
// Excludes buses, U-Bahn, trams and WLB, which come from Wiener Linien.
#define OEBB_PRODUCTS_FILTER "1111110000000000"
#define OEBB_MAX_JOURNEYS 30

class OEBBDeparture {
    private:
        WiFiClientSecure secure_client;
        SemaphoreHandle_t internal_mutex;
        TimerHandle_t handle_timer_update;
        TaskHandle_t handle_task_update;
        TaskHandle_t notification;
        std::vector<Monitor> monitors;

        static void task_update(void *pvParameters);

        static void callback_timer_update(TimerHandle_t xTimer);

        void fill_monitors_from_json(JsonDocument& root);

    public:
        explicit OEBBDeparture();

        /**
         * @brief Start the update task and timer, or trigger an immediate update if already running.
         */
        void setup();

        void set_notification(TaskHandle_t task);

        void get_latest_snapshot(std::vector<Monitor>& data);
};

#endif//__OEBB_H__
