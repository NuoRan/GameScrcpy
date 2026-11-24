package com.gamescrcpy.server.device;

import com.gamescrcpy.server.Log;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.List;

public final class DeviceStateJournal {

    public static final Path PARENT = Path.of("/data/local/tmp");
    public static final Path DIRECTORY = PARENT.resolve("gamescrcpy-state");

    private final Path file;
    private boolean unwritable;

    public DeviceStateJournal(String name) {
        this.file = DIRECTORY.resolve(name + ".state");
    }

    public List<String> read() {
        if (!Files.isRegularFile(file)) {
            return List.of();
        }
        try {
            return Files.readAllLines(file, StandardCharsets.UTF_8);
        } catch (IOException | RuntimeException e) {
            Log.w("cannot read the record of what the phone's setting was before the last session: " + file, e);
            return List.of();
        }
    }

    public void write(List<String> lines) {
        writeAll(lines);
    }

    public void write(String line) {
        writeAll(List.of(line));
    }

    private void writeAll(List<String> lines) {
        if (unwritable) {
            return;
        }
        if (!Files.isDirectory(PARENT)) {
            unwritable = true;
            Log.w("this phone has no " + PARENT + ", so the settings a session changes cannot be remembered "
                + "if the session is killed");
            return;
        }
        try {
            Files.createDirectories(DIRECTORY);
            final Path staging = DIRECTORY.resolve(file.getFileName() + ".new");
            Files.write(staging, lines, StandardCharsets.UTF_8);
            Files.move(staging, file, StandardCopyOption.REPLACE_EXISTING, StandardCopyOption.ATOMIC_MOVE);
        } catch (IOException | RuntimeException e) {
            Log.w("cannot remember what the phone's setting was before this session: " + file, e);
        }
    }

    public void clear() {
        if (!Files.isRegularFile(file)) {
            return;
        }
        try {
            Files.deleteIfExists(file);
        } catch (IOException | RuntimeException e) {
            Log.w("cannot forget the record of the phone's setting: " + file, e);
        }
    }
}