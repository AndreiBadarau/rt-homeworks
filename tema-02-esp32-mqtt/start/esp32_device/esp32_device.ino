#include "config.h"
#include "connection.h"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>

// ========================================
// CONFIGURAREA PARAMETRILOR
// ========================================

volatile uint32_t periodMs = PERIOD_MS_INITIAL;
volatile float threshold = THRESHOLD_INITIAL;

// Prioritatile taskurilor
const int PRIORITY_PERIODIC = 4;
const int PRIORITY_SPORADIC = 5;
const int PRIORITY_APERIODIC = 3;

// ========================================
// STRUCTURILE DE DATE
// ========================================

// Eveniment de alarma
struct AlarmEvent {
    float temperature;
    float threshold;
};

// Comanda MQTT
struct Command {
    char text[COMMAND_MAX_LEN];
};

// ========================================
// COZILE FREERTOS
// ========================================

QueueHandle_t alarmQueue;
QueueHandle_t commandQueue;

// ========================================
// SENZORUL DE TEMPERATURA
// ========================================

float read_temperature(void) {

#if WOKWI_SIMULATION

    static float temperature = 38.0f;

    temperature += random(-100, 101) / 100.0f;

    temperature = constrain(temperature, 30.0f, 55.0f);

    return temperature;

#else

    return temperatureRead();

#endif
}

// ========================================
// CALLBACK MQTT
// ========================================

void command_received(const char* text) {

    Command command;

    snprintf(
        command.text,
        sizeof(command.text),
        "%s",
        text
    );

    // Introducerea comenzii in coada fara blocare
    if (xQueueSend(commandQueue, &command, 0) != pdTRUE) {

        Serial.println("[MQTT] Coada de comenzi este plina!");
    }
}

// ========================================
// TODO 1 - TASK PERIODIC
// ========================================

void periodicTask(void* parameters) {

    Serial.println("[PERIODIC] Task pornit");

    // Momentul initial al grilei temporale
    TickType_t lastWakeTime = xTaskGetTickCount();

    for (;;) {

        // Citirea temperaturii
        float temperature = read_temperature();

        // Citirea pragului curent
        float currentThreshold = threshold;

        // Obtinerea timestamp-ului
        int64_t timestamp = epoch_ms();

        // Construirea mesajului MQTT
        char message[128];

        snprintf(
            message,
            sizeof(message),
            "%s;%lld;%.2f",
            DEVICE_ID,
            (long long)timestamp,
            temperature
        );

        // Publicarea telemetriei
        if (mqtt_publish("telemetry", message)) {

            Serial.printf(
                "[PERIODIC] Telemetry: %s\n",
                message
            );

        } else {

            Serial.println(
                "[PERIODIC] Eroare publicare MQTT"
            );
        }

        // Verificarea pragului de temperatura
        if (temperature > currentThreshold) {

            AlarmEvent event;

            event.temperature = temperature;
            event.threshold = currentThreshold;

            // Trimiterea evenimentului fara blocare
            if (xQueueSend(alarmQueue, &event, 0) == pdTRUE) {

                Serial.printf(
                    "[PERIODIC] Eveniment alarma: %.2f > %.2f\n",
                    temperature,
                    currentThreshold
                );

            } else {

                Serial.println(
                    "[PERIODIC] Coada de alarme este plina!"
                );
            }
        }

        // Asteptare absoluta pana la urmatoarea eliberare
        xTaskDelayUntil(
            &lastWakeTime,
            pdMS_TO_TICKS(periodMs)
        );
    }
}

// ========================================
// TODO 2 - TASK SPORADIC
// ========================================

void sporadicTask(void* parameters) {

    Serial.println("[SPORADIC] Task pornit");

    AlarmEvent event;

    // Momentul ultimei alarme acceptate
    TickType_t lastRelease = 0;

    // Prima alarma este acceptata imediat
    bool firstAlarm = true;

    // Conversia intervalului minim in tick-uri
    const TickType_t minInterval =
        pdMS_TO_TICKS(MIN_INTERARRIVAL_MS);

    for (;;) {

        // Asteptarea unui eveniment de alarma
        if (xQueueReceive(
                alarmQueue,
                &event,
                portMAX_DELAY
            ) == pdTRUE) {

            // Momentul curent
            TickType_t currentTime = xTaskGetTickCount();

            // Timpul scurs de la ultima alarma acceptata
            TickType_t elapsed = currentTime - lastRelease;

            // Verificarea intervalului minim
            if (!firstAlarm && elapsed < minInterval) {

                Serial.printf(
                    "[SPORADIC] Alarma RESPINSA: %.2f C "
                    "(au trecut %lu ms)\n",
                    event.temperature,
                    (unsigned long)(elapsed * portTICK_PERIOD_MS)
                );

                continue;
            }

            // Acceptarea alarmei
            firstAlarm = false;
            lastRelease = currentTime;

            // Obtinerea timestamp-ului
            int64_t timestamp = epoch_ms();

            // Construirea mesajului MQTT
            char message[128];

            snprintf(
                message,
                sizeof(message),
                "%s;%lld;%.2f;%.2f",
                DEVICE_ID,
                (long long)timestamp,
                event.temperature,
                event.threshold
            );

            // Publicarea alarmei
            if (mqtt_publish("alarm", message)) {

                Serial.printf(
                    "[SPORADIC] Alarma ACCEPTATA: %s\n",
                    message
                );

            } else {

                Serial.println(
                    "[SPORADIC] Eroare publicare MQTT"
                );
            }
        }
    }
}

// ========================================
// TODO 3 - TASK APERIODIC
// ========================================

void executeCommand(char* text,
                    char* response,
                    size_t responseSize) {

    char* savePtr = NULL;

    // Separarea comenzii de argumente
    char* command = strtok_r(text, " \t\r\n", &savePtr);
    char* argument = strtok_r(NULL, " \t\r\n", &savePtr);
    char* extra = strtok_r(NULL, " \t\r\n", &savePtr);

    // Verificarea unei comenzi goale
    if (command == NULL) {

        snprintf(response, responseSize,
                 "ERROR Empty command");
        return;
    }

    // ========================================
    // SET_INTERVAL
    // ========================================

    if (strcmp(command, "SET_INTERVAL") == 0) {

        if (argument == NULL || extra != NULL) {

            snprintf(response, responseSize,
                     "ERROR Invalid arguments");
            return;
        }

        char* endPtr;

        errno = 0;

        long value = strtol(argument, &endPtr, 10);

        if (errno == ERANGE ||
            *endPtr != '\0' ||
            value <= 0 ||
            value > 3600000 ||
            pdMS_TO_TICKS(value) == 0) {

            snprintf(response, responseSize,
                     "ERROR Invalid interval");
            return;
        }

        periodMs = (uint32_t)value;

        snprintf(
            response,
            responseSize,
            "OK SET_INTERVAL %lu",
            (unsigned long)periodMs
        );
    }

    // ========================================
    // SET_THRESHOLD
    // ========================================

    else if (strcmp(command, "SET_THRESHOLD") == 0) {

        if (argument == NULL || extra != NULL) {

            snprintf(response, responseSize,
                     "ERROR Invalid arguments");
            return;
        }

        char* endPtr;

        errno = 0;

        float value = strtof(argument, &endPtr);

        if (errno == ERANGE ||
            *endPtr != '\0' ||
            !isfinite(value)) {

            snprintf(response, responseSize,
                     "ERROR Invalid threshold");
            return;
        }

        threshold = value;

        snprintf(
            response,
            responseSize,
            "OK SET_THRESHOLD %.2f",
            threshold
        );
    }

    // ========================================
    // RESET
    // ========================================

    else if (strcmp(command, "RESET") == 0) {

        if (argument != NULL) {

            snprintf(response, responseSize,
                     "ERROR RESET takes no arguments");
            return;
        }

        periodMs = PERIOD_MS_INITIAL;
        threshold = THRESHOLD_INITIAL;

        snprintf(
            response,
            responseSize,
            "OK RESET"
        );
    }

    // ========================================
    // STATUS
    // ========================================

    else if (strcmp(command, "STATUS") == 0) {

        if (argument != NULL) {

            snprintf(response, responseSize,
                     "ERROR STATUS takes no arguments");
            return;
        }

        snprintf(
            response,
            responseSize,
            "OK STATUS interval=%lu threshold=%.2f",
            (unsigned long)periodMs,
            threshold
        );
    }

    // ========================================
    // COMANDA NECUNOSCUTA
    // ========================================

    else {

        snprintf(
            response,
            responseSize,
            "ERROR Unknown command"
        );
    }
}

void aperiodicTask(void* parameters) {

    Serial.println("[APERIODIC] Task pornit");

    Command command;

    for (;;) {

        // Asteptarea unei comenzi MQTT
        if (xQueueReceive(
                commandQueue,
                &command,
                portMAX_DELAY
            ) == pdTRUE) {

            Serial.printf(
                "[APERIODIC] Comanda primita: %s\n",
                command.text
            );

            // Buffer pentru rezultatul comenzii
            char response[128];

            // Executarea comenzii
            executeCommand(
                command.text,
                response,
                sizeof(response)
            );

            // Obtinerea timestamp-ului
            int64_t timestamp = epoch_ms();

            // Construirea mesajului de confirmare
            char message[192];

            snprintf(
                message,
                sizeof(message),
                "%s;%lld;%s",
                DEVICE_ID,
                (long long)timestamp,
                response
            );

            // Publicarea confirmarii
            if (mqtt_publish("status", message)) {

                Serial.printf(
                    "[APERIODIC] Status: %s\n",
                    message
                );

            } else {

                Serial.println(
                    "[APERIODIC] Eroare publicare MQTT"
                );
            }
        }
    }
}
// ========================================
// TODO 0 - INITIALIZAREA APLICATIEI
// ========================================

void setup() {

    Serial.begin(115200);

#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0);
#endif

    uint32_t t = millis();

    while (!Serial && millis() - t < 3000) {
        delay(10);
    }

    delay(200);

    Serial.println();

    Serial.printf(
        "=== TEMA 02: STUDENT %s, DEVICE_ID %s ===\n",
        STUDENT,
        DEVICE_ID
    );

    // Conectarea la WiFi
    wifi_connect();

    // Sincronizarea timpului
    time_sync();

    // Crearea cozilor FreeRTOS
    alarmQueue = xQueueCreate(10, sizeof(AlarmEvent));

    commandQueue = xQueueCreate(10, sizeof(Command));

    // Verificarea crearii cozilor
    if (alarmQueue == NULL || commandQueue == NULL) {

        Serial.println("EROARE: Cozile nu au fost create!");

        while (true) {
            delay(1000);
        }
    }

    Serial.println("[SETUP] Cozi create cu succes");

    // Pornirea clientului MQTT
    mqtt_start();

    // Crearea taskului periodic
    BaseType_t periodicResult = xTaskCreate(
        periodicTask,
        "PeriodicTask",
        4096,
        NULL,
        PRIORITY_PERIODIC,
        NULL
    );

    // Crearea taskului sporadic
    BaseType_t sporadicResult = xTaskCreate(
        sporadicTask,
        "SporadicTask",
        4096,
        NULL,
        PRIORITY_SPORADIC,
        NULL
    );

    // Crearea taskului aperiodic
    BaseType_t aperiodicResult = xTaskCreate(
        aperiodicTask,
        "AperiodicTask",
        4096,
        NULL,
        PRIORITY_APERIODIC,
        NULL
    );

    // Verificarea crearii taskurilor
    if (periodicResult != pdPASS ||
        sporadicResult != pdPASS ||
        aperiodicResult != pdPASS) {

        Serial.println("EROARE: Crearea taskurilor a esuat!");

        delay(1000);
        ESP.restart();
    }

    Serial.println("[SETUP] Taskuri create cu succes");
}

// ========================================
// LOOP ARDUINO
// ========================================

void loop() {

    delay(1000);
}