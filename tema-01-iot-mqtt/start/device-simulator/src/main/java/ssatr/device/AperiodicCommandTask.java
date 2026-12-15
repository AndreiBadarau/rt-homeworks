package ssatr.device;

import java.util.concurrent.BlockingQueue;
import java.util.Locale;

/**
 * TASK APERIODIC: execută comenzile primite de la business service.
 *
 * Comenzile sosesc oricând, pe MQTT, fără un interval minim între ele, și sunt
 * puse în coada commands. Fiecare comandă eliberează un job al taskului.
 * Comenzi care trebuie suportate:
 *
 *   SET_INTERVAL <ms>       schimbă perioada T a taskului periodic
 *   SET_THRESHOLD <valoare> schimbă pragul de alarmă
 *   RESET                   readuce senzorul la valoarea inițială
 *   STATUS                  raportează perioada și pragul curente
 *
 * După executarea fiecărei comenzi, device-ul publică pe Config.statusTopic(deviceId)
 * o confirmare: "deviceId;timestamp;text", de exemplu
 * "device-1;1727600000000;OK SET_INTERVAL 1000".
 */
public class AperiodicCommandTask implements Runnable {

    private final String deviceId;
    private final TemperatureSensor sensor;
    private final MqttConnection mqtt;
    private final BlockingQueue<String> commands;
    private final PeriodicTelemetryTask periodic;

    public AperiodicCommandTask(String deviceId, TemperatureSensor sensor, MqttConnection mqtt,
                                BlockingQueue<String> commands, PeriodicTelemetryTask periodic) {
        this.deviceId = deviceId;
        this.sensor = sensor;
        this.mqtt = mqtt;
        this.commands = commands;
        this.periodic = periodic;
    }

    @Override
    public void run() {
        // TODO 3: implementați taskul aperiodic:
        //   - preluați comenzile din coadă: commands.take()
        //   - separați numele comenzii de parametru: command.split(" ")
        //   - executați comanda (periodic.setPeriodMs(...), sensor.reset() etc.)
        //   - publicați confirmarea pe Config.statusTopic(deviceId)
        //   - o comandă necunoscută sau un parametru invalid nu trebuie să
        //     oprească taskul: publicați "ERROR <motiv>"
        //
        // Vezi exemplul exemple/01-taskuri/.../AperiodicTaskExample.java

        try {
            while (!Thread.currentThread().isInterrupted()) {

                // Asteptarea unei comenzi
                String command = commands.take().trim();

                System.out.println("Comanda primita: " + command);

                // Executarea comenzii
                String response = executeCommand(command);

                // Construirea mesajului de confirmare
                String message = String.format(
                        Locale.US,
                        "%s;%d;%s",
                        deviceId,
                        System.currentTimeMillis(),
                        response
                );

                // Publicarea confirmarii
                mqtt.publish(Config.statusTopic(deviceId), message);

                System.out.println("Status: " + message);
            }

        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
    }

    private String executeCommand(String command) {

        String[] parts = command.split("\\s+");

        try {
            switch (parts[0].toUpperCase(Locale.ROOT)) {

                case "SET_INTERVAL":

                    if (parts.length != 2) {
                        return "ERROR SET_INTERVAL requires one argument";
                    }

                    long interval = Long.parseLong(parts[1]);

                    if (interval <= 0 ||
                            interval > Long.MAX_VALUE / 1_000_000L) {
                        return "ERROR Invalid interval";
                    }

                    periodic.setPeriodMs(interval);

                    return "OK SET_INTERVAL " + interval;

                case "SET_THRESHOLD":

                    if (parts.length != 2) {
                        return "ERROR SET_THRESHOLD requires one argument";
                    }

                    double threshold = Double.parseDouble(parts[1]);

                    if (!Double.isFinite(threshold)) {
                        return "ERROR Invalid threshold";
                    }

                    periodic.setThreshold(threshold);

                    return "OK SET_THRESHOLD " + threshold;

                case "RESET":

                    if (parts.length != 1) {
                        return "ERROR RESET takes no arguments";
                    }

                    sensor.reset();

                    return "OK RESET";

                case "STATUS":

                    if (parts.length != 1) {
                        return "ERROR STATUS takes no arguments";
                    }

                    return String.format(
                            Locale.US,
                            "OK STATUS interval=%d threshold=%.2f",
                            periodic.getPeriodMs(),
                            periodic.getThreshold()
                    );

                default:
                    return "ERROR Unknown command";
            }

        } catch (NumberFormatException e) {
            return "ERROR Invalid numeric value";
        }
    }
}
