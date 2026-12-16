package ssatr.service;

import java.util.Scanner;

/**
 * Consola operatorului: citește comenzi de la tastatură.
 *
 *   show                               afișează dashboard-ul
 *   <deviceId> <COMANDA> [parametru]   trimite o comandă unui device, de exemplu
 *                                      device-1 SET_INTERVAL 1000
 *   help                               afișează comenzile
 *   exit                               oprește serviciul
 */
public class CommandConsole implements Runnable {

    private final MqttConnection mqtt;
    private final Dashboard dashboard;

    public CommandConsole(MqttConnection mqtt, Dashboard dashboard) {
        this.mqtt = mqtt;
        this.dashboard = dashboard;
    }

    @Override
    public void run() {

        Scanner scanner = new Scanner(System.in);

        printHelp();

        while (scanner.hasNextLine()) {

            String line = scanner.nextLine().trim();

            if (line.isEmpty()) {
                continue;
            }

            switch (line.toLowerCase(java.util.Locale.ROOT)) {

                case "show":
                    dashboard.print();
                    break;

                case "help":
                    printHelp();
                    break;

                case "quit":
                case "exit":
                    System.out.println("Stopping Business Service...");
                    return;

                default:
                    sendCommand(line);
                    break;
            }
        }
    }

    private void sendCommand(String line) {

        // Separarea identificatorului de comanda
        String[] parts = line.split("\\s+", 2);

        // Verificarea formatului
        if (parts.length != 2) {
            System.out.println(
                    "ERROR: Expected <deviceId> <command>"
            );
            return;
        }

        String deviceId = parts[0];
        String command = parts[1].trim();

        // Validarea identificatorului
        if (!deviceId.matches("[a-zA-Z0-9._-]+")) {
            System.out.println("ERROR: Invalid device ID");
            return;
        }

        // Construirea topicului MQTT
        String topic = Config.commandTopic(deviceId);

        // Publicarea comenzii
        mqtt.publish(topic, command);

        System.out.println(
                "[COMMAND] " + deviceId + " -> " + command
        );
    }

    private void printHelp() {

        System.out.println();
        System.out.println("=".repeat(60));
        System.out.println("                  BUSINESS SERVICE");
        System.out.println("=".repeat(60));

        System.out.println("Available commands:");
        System.out.println();

        System.out.println("show");
        System.out.println("help");
        System.out.println("quit");

        System.out.println();
        System.out.println("Device commands:");
        System.out.println();

        System.out.println("<deviceId> SET_INTERVAL <ms>");
        System.out.println("<deviceId> SET_THRESHOLD <value>");
        System.out.println("<deviceId> RESET");
        System.out.println("<deviceId> STATUS");

        System.out.println();
        System.out.println("Examples:");
        System.out.println();

        System.out.println("device-1 SET_INTERVAL 1000");
        System.out.println("device-1 SET_THRESHOLD 25");
        System.out.println("device-1 RESET");
        System.out.println("device-1 STATUS");

        System.out.println("=".repeat(60));
        System.out.println();
    }
}
