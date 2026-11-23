package com.gamescrcpy.server;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;

public final class Options {

    public static final int DEFAULT_TOUCH_LEAD_MILLIS = 5;
    public static final int BLOCK_INPUT_AUTOMATIC = -1;
    public static final int BLOCK_INPUT_OFF = 0;
    public static final int BLOCK_INPUT_ON = 1;

    public final int protocolVersion;
    public final String socketName;
    public final boolean udp;
    public final int udpPort;
    public final long lingerMillis;
    public final String logLevel;
    public final int touchLeadMillis;
    public final int blockInput;
    public final boolean stayAwake;

    private Options(int protocolVersion, String socketName, boolean udp, int udpPort, long lingerMillis,
                    String logLevel, int touchLeadMillis, int blockInput, boolean stayAwake) {
        this.protocolVersion = protocolVersion;
        this.socketName = socketName;
        this.udp = udp;
        this.udpPort = udpPort;
        this.lingerMillis = lingerMillis;
        this.logLevel = logLevel;
        this.touchLeadMillis = touchLeadMillis;
        this.blockInput = blockInput;
        this.stayAwake = stayAwake;
    }

    public static Options parse(String... args) {
        if (args.length == 0) {
            throw new IllegalArgumentException("missing protocol version");
        }
        final int version = parseInteger("protocol version", args[0], 1, 0xFFFF);
        String socket = null;
        boolean udp = false;
        int udpPort = 0;
        long linger = 15_000;
        String log = "info";
        int lead = DEFAULT_TOUCH_LEAD_MILLIS;
        int block = BLOCK_INPUT_AUTOMATIC;
        boolean awake = false;
        for (int i = 1; i < args.length; ++i) {
            final int equals = args[i].indexOf('=');
            if (equals <= 0) {
                throw new IllegalArgumentException("malformed argument: " + args[i]);
            }
            final String key = args[i].substring(0, equals);
            final String value = args[i].substring(equals + 1);
            switch (key) {
                case "socket" -> {
                    if (!value.matches("[A-Za-z0-9_]{1,64}")) {
                        throw new IllegalArgumentException("malformed socket name: " + value);
                    }
                    socket = value;
                }
                case "transport" -> {
                    if (!value.matches("adb|udp")) {
                        throw new IllegalArgumentException("unsupported transport: " + value);
                    }
                    udp = value.equals("udp");
                }
                case "udpPort" -> udpPort = parseInteger("udpPort", value, 0, 65_535);
                case "lingerMs" -> linger = parseInteger("lingerMs", value, 0, 600_000);
                case "touchLead" -> lead = parseInteger("touchLead", value, 0, 8);
                case "blockInput" -> {
                    if (!value.matches("0|1")) {
                        throw new IllegalArgumentException("malformed blockInput: " + value);
                    }
                    block = value.equals("1") ? BLOCK_INPUT_ON : BLOCK_INPUT_OFF;
                }
                case "stayAwake" -> {
                    if (!value.matches("0|1")) {
                        throw new IllegalArgumentException("malformed stayAwake: " + value);
                    }
                    awake = value.equals("1");
                }
                case "log" -> {
                    if (!value.matches("trace|debug|info|warning|error")) {
                        throw new IllegalArgumentException("unknown log level: " + value);
                    }
                    log = value;
                }
                default -> throw new IllegalArgumentException("unknown argument: " + key);
            }
        }
        if (socket == null) {
            throw new IllegalArgumentException("missing socket=<name>");
        }
        return new Options(version, socket, udp, udpPort, linger, log, lead, block, awake);
    }

    public static byte[] readToken(InputStream input) throws IOException {
        final BufferedReader reader = new BufferedReader(new InputStreamReader(input, StandardCharsets.US_ASCII));
        final String line = reader.readLine();
        if (line == null || !line.matches("GS_TOKEN=[0-9a-f]{32}")) {
            throw new IllegalArgumentException("standard input must start with GS_TOKEN=<32 lowercase hex digits>");
        }
        final byte[] token = new byte[16];
        for (int i = 0; i < token.length; ++i) {
            token[i] = (byte) Integer.parseInt(line.substring(9 + 2 * i, 11 + 2 * i), 16);
        }
        return token;
    }

    private static int parseInteger(String what, String text, int min, int max) {
        try {
            final int value = Integer.parseInt(text);
            if (value < min || value > max) {
                throw new IllegalArgumentException(what + " out of range: " + text);
            }
            return value;
        } catch (NumberFormatException e) {
            throw new IllegalArgumentException("malformed " + what + ": " + text, e);
        }
    }
}
