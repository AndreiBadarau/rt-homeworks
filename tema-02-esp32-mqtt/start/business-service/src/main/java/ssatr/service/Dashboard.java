package ssatr.service;

/**
 * Ultima stare cunoscută a fiecărui device: ultima temperatură, momentul
 * ultimului mesaj, numărul de alarme etc.
 *
 * Este actualizată de thread-urile MessageProcessor și citită de CommandConsole,
 * deci accesul trebuie sincronizat.
 */

import java.util.Locale;
import java.util.Map;
import java.util.TreeMap;


public class Dashboard {

    // TODO 5: alegeți structura de date pentru starea device-urilor
    //   (de exemplu un Map<String, ...> cu cheia deviceId)
    //   și adăugați metodele de actualizare apelate din MessageProcessor.

    // Starea unui dispozitiv
    private static class DeviceState {

        Double lastTemperature = null;
        long lastTemperatureTimestamp = -1;
        long lastMessageTimestamp = -1;
        long alarmCount = 0;
    }

    // Colectia de dispozitive
    private final Map<String, DeviceState> devices = new TreeMap<>();

    // Actualizarea informatiilor unui dispozitiv
    public synchronized void update(String kind, String message) {

        String[] parts = message.split(";", -1);

        if (parts.length < 3 || parts[0].isBlank()) {
            System.err.println("Mesaj invalid: " + message);
            return;
        }

        try {
            String deviceId = parts[0];
            long timestamp = Long.parseLong(parts[1]);

            Double temperature = null;

            // Extragerea temperaturii
            switch (kind) {

                case "telemetry":
                    temperature = Double.parseDouble(parts[2]);
                    break;

                case "alarm":

                    if (parts.length < 4) {
                        System.err.println("Alarma invalida: " + message);
                        return;
                    }

                    temperature = Double.parseDouble(parts[2]);
                    break;

                case "status":
                    break;

                default:
                    return;
            }

            // Validarea temperaturii
            if (temperature != null && !Double.isFinite(temperature)) {
                System.err.println("Temperatura invalida: " + message);
                return;
            }

            // Crearea dispozitivului daca nu exista
            DeviceState state = devices.computeIfAbsent(
                    deviceId,
                    id -> new DeviceState()
            );

            // Actualizarea timpului ultimului mesaj
            state.lastMessageTimestamp = Math.max(
                    state.lastMessageTimestamp,
                    timestamp
            );

            // Actualizarea ultimei temperaturi
            if (temperature != null &&
                    timestamp >= state.lastTemperatureTimestamp) {

                state.lastTemperature = temperature;
                state.lastTemperatureTimestamp = timestamp;
            }

            // Incrementarea numarului de alarme
            if (kind.equals("alarm")) {
                state.alarmCount++;
            }

        } catch (NumberFormatException e) {
            System.err.println("Format numeric invalid: " + message);
        }
    }

    /** Afișează un tabel cu starea tuturor device-urilor. */
    public void print() {
        // TODO 5: afișați câte un rând pentru fiecare device, de exemplu:
        //   DEVICE     TEMP    ULTIMUL MESAJ   ALARME
        //   device-1   23.41   acum 1 s        2
        System.out.println();
        System.out.println("=".repeat(70));
        System.out.println("                         DEVICE DASHBOARD");
        System.out.println("=".repeat(70));

        if (devices.isEmpty()) {
            System.out.println("No devices available.");
            System.out.println("=".repeat(70));
            return;
        }

        System.out.printf(
                "%-20s %-18s %-18s %-10s%n",
                "Device ID",
                "Temperature",
                "Last message",
                "Alarms"
        );

        System.out.println("-".repeat(70));

        long currentTime = System.currentTimeMillis();

        for (Map.Entry<String, DeviceState> entry : devices.entrySet()) {

            String deviceId = entry.getKey();
            DeviceState state = entry.getValue();

            // Calcularea timpului de la ultimul mesaj
            double elapsedSeconds = Math.max(
                    0L,
                    currentTime - state.lastMessageTimestamp
            ) / 1000.0;

            // Formatarea temperaturii
            String temperature = state.lastTemperature != null
                    ? String.format(
                    Locale.US,
                    "%.2f C",
                    state.lastTemperature
            )
                    : "N/A";

            // Formatarea timpului
            String elapsed = String.format(
                    Locale.US,
                    "%.2f s",
                    elapsedSeconds
            );

            // Afisarea dispozitivului
            System.out.printf(
                    "%-20s %-18s %-18s %-10d%n",
                    deviceId,
                    temperature,
                    elapsed,
                    state.alarmCount
            );
        }

        System.out.println("=".repeat(70));
        System.out.println();
    }
}
