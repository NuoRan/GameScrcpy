package com.gamescrcpy.server.uhid;

import com.gamescrcpy.protocol.Message;
import com.gamescrcpy.protocol.Messages.UhidCreate;
import com.gamescrcpy.protocol.Messages.UhidDestroy;
import com.gamescrcpy.protocol.Messages.UhidFeature;
import com.gamescrcpy.protocol.Messages.UhidInput;
import com.gamescrcpy.protocol.Messages.UhidStatus;
import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.ThreadPriority;
import com.gamescrcpy.server.wrappers.InputDevices;
import com.gamescrcpy.server.wrappers.PlatformException;
import java.io.IOException;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;
import java.util.function.Consumer;

public final class UhidManager {

    public interface Client {
        void send(Message message);
    }

    public interface Failures {
        void failed(int id, String reason);
    }

    public interface Inputs {
        List<InputDevices.Device> list();

        InputDevices.Vibration vibrates(int id);

        AutoCloseable watch(Consumer<InputDevices.Device> added);
    }

    public static final int MAX_DEVICES = 8;
    public static final int MAX_FEATURES = 16;
    public static final long STATUS_LIMIT_MS = 1500;

    private final UhidFile.Opener opener;
    private final Client client;
    private final Failures failures;
    private final Inputs inputs;
    private final Map<Integer, UhidDevice> devices = new LinkedHashMap<>();
    private final Map<Integer, Map<Integer, byte[]>> features = new LinkedHashMap<>();

    public UhidManager(UhidFile.Opener opener, Client client, Inputs inputs) {
        this(opener, client, (id, reason) -> Log.w("UHID device " + id + ": " + reason), inputs);
    }

    public UhidManager(UhidFile.Opener opener, Client client, Failures failures, Inputs inputs) {
        this.opener = opener;
        this.client = client;
        this.failures = failures;
        this.inputs = inputs;
    }

    public static UhidManager onPhone(UhidFile.Opener opener, Client client) {
        Inputs inputs = null;
        try {
            final InputDevices devices = InputDevices.create();
            inputs = new Inputs() {
                @Override
                public List<InputDevices.Device> list() {
                    return devices.list();
                }

                @Override
                public InputDevices.Vibration vibrates(int id) {
                    return devices.vibrates(id);
                }

                @Override
                public AutoCloseable watch(Consumer<InputDevices.Device> added) {
                    return devices.watch(added);
                }
            };
        } catch (PlatformException e) {
            Log.w("input devices cannot be listed: new UHID devices stay unconfirmed", e);
        }
        return new UhidManager(opener, client, (id, reason) -> Log.w("UHID device " + id + ": " + reason), inputs);
    }

    public static boolean available(UhidFile.Opener opener) {
        try {
            opener.open().close();
            return true;
        } catch (IOException | RuntimeException e) {
            Log.w("no UHID devices: touches can only be injected", e);
            return false;
        }
    }

    public void feature(UhidFeature message) {
        Map<Integer, byte[]> table = features.get(message.id);
        if (table == null) {
            if (features.size() >= MAX_DEVICES) {
                Log.w("feature report " + message.reportNumber + " of UHID device " + message.id
                        + " dropped: too many devices wait for theirs");
                return;
            }
            table = new LinkedHashMap<>();
            features.put(message.id, table);
        }
        if (!table.containsKey(message.reportNumber) && table.size() >= MAX_FEATURES) {
            Log.w("feature report " + message.reportNumber + " of UHID device " + message.id
                    + " dropped: a device keeps at most " + MAX_FEATURES);
            return;
        }
        table.put(message.reportNumber, message.data.clone());
    }

    public void create(UhidCreate message) {
        final Map<Integer, byte[]> given = features.remove(message.id);
        final UhidDevice replaced;
        final boolean full;
        synchronized (devices) {
            replaced = devices.remove(message.id);
            full = devices.size() >= MAX_DEVICES;
        }
        if (replaced != null) {
            replaced.destroy();
        }
        if (full) {
            Log.w("UHID device " + message.id + " not made: a session has at most " + MAX_DEVICES);
            report(message.id, UhidStatus.REFUSED, UhidStatus.VIBRATION_UNKNOWN);
            return;
        }
        final Set<Integer> before = present();
        final UhidDevice device;
        try {
            device = UhidDevice.create(opener, message, given != null ? given : Map.of(), client, this::deviceFailed);
        } catch (IOException | RuntimeException e) {
            Log.w("cannot make UHID device " + message.id, e);
            report(message.id, UhidStatus.REFUSED, UhidStatus.VIBRATION_UNKNOWN);
            return;
        }
        synchronized (devices) {
            devices.put(message.id, device);
        }
        Log.i("UHID device " + message.id + " made: " + message.name);
        device.start();
        watch(device, message.vendorId, message.productId, before);
    }

    private void deviceFailed(int id, String reason) {
        synchronized (devices) {
            devices.remove(id);
        }
        Log.w("UHID device " + id + " is gone from the session: " + reason);
        report(id, UhidStatus.FAILED, UhidStatus.VIBRATION_UNKNOWN);
    }

    public void input(UhidInput message) {
        final UhidDevice device;
        synchronized (devices) {
            device = devices.get(message.id);
        }
        if (device != null) {
            device.input(message.report);
        }
    }

    public void destroy(UhidDestroy message) {
        features.remove(message.id);
        final UhidDevice device;
        synchronized (devices) {
            device = devices.remove(message.id);
        }
        if (device != null) {
            device.destroy();
            Log.i("UHID device " + message.id + " destroyed");
        }
    }

    public void connectionLost() {
        features.clear();
        final List<UhidDevice> all;
        synchronized (devices) {
            all = List.copyOf(devices.values());
            devices.clear();
        }
        for (UhidDevice device : all) {
            device.release();
            device.destroy();
        }
    }

    private Set<Integer> present() {
        final Set<Integer> ids = new HashSet<>();
        if (inputs == null) {
            return ids;
        }
        try {
            for (InputDevices.Device each : inputs.list()) {
                ids.add(each.id());
            }
        } catch (RuntimeException e) {
            Log.w("cannot list the input devices before making a UHID device", e);
        }
        return ids;
    }

    private void watch(UhidDevice device, int vendorId, int productId, Set<Integer> before) {
        if (inputs == null) {
            reportUnlessGone(device, UhidStatus.UNKNOWN, UhidStatus.VIBRATION_UNKNOWN);
            return;
        }
        final BlockingQueue<InputDevices.Device> added = new LinkedBlockingQueue<>();
        final AutoCloseable registration;
        try {
            registration = inputs.watch(added::offer);
        } catch (RuntimeException e) {
            Log.w("cannot hear of new input devices on this phone: UHID device " + device.id()
                    + " stays unconfirmed", e);
            reportUnlessGone(device, UhidStatus.UNKNOWN, UhidStatus.VIBRATION_UNKNOWN);
            return;
        }
        final Thread watcher = new Thread(ThreadPriority.atDefault(
                () -> lookFor(device, vendorId, productId, before, added, registration)),
                "gs-uhid-status-" + device.id());
        watcher.setDaemon(true);
        watcher.start();
    }

    private void lookFor(UhidDevice device, int vendorId, int productId, Set<Integer> before,
                         BlockingQueue<InputDevices.Device> added, AutoCloseable registration) {
        try {
            final InputDevices.Device existing = appeared(vendorId, productId, before);
            if (existing != null) {
                reportUnlessGone(device, UhidStatus.RECOGNIZED, vibrates(existing.id()));
                return;
            }
            final long deadline = System.nanoTime() + TimeUnit.MILLISECONDS.toNanos(STATUS_LIMIT_MS);
            while (!device.destroyed()) {
                final long remaining = deadline - System.nanoTime();
                final InputDevices.Device found = remaining > 0 ? added.poll(remaining, TimeUnit.NANOSECONDS) : null;
                if (found == null) {
                    if (!device.destroyed()) {
                        Log.w("UHID device " + device.id() + " did not show up among the phone's input devices within "
                                + STATUS_LIMIT_MS + " ms");
                        reportUnlessGone(device, UhidStatus.REFUSED, UhidStatus.VIBRATION_UNKNOWN);
                    }
                    return;
                }
                if (!before.contains(found.id()) && found.vendorId() == vendorId && found.productId() == productId) {
                    reportUnlessGone(device, UhidStatus.RECOGNIZED, vibrates(found.id()));
                    return;
                }
            }
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        } finally {
            close(registration);
        }
    }

    private static void close(AutoCloseable registration) {
        try {
            registration.close();
        } catch (Exception e) {
            Log.w("cannot stop hearing of new input devices", e);
        }
    }

    private InputDevices.Device appeared(int vendorId, int productId, Set<Integer> before) {
        try {
            for (InputDevices.Device each : inputs.list()) {
                if (!before.contains(each.id()) && each.vendorId() == vendorId && each.productId() == productId) {
                    return each;
                }
            }
        } catch (RuntimeException e) {
            Log.w("cannot list the input devices", e);
        }
        return null;
    }

    private int vibrates(int id) {
        try {
            return switch (inputs.vibrates(id)) {
                case PRESENT -> UhidStatus.VIBRATION_PRESENT;
                case ABSENT -> UhidStatus.VIBRATION_ABSENT;
                case UNKNOWN -> UhidStatus.VIBRATION_UNKNOWN;
            };
        } catch (RuntimeException e) {
            Log.w("cannot read whether input device " + id + " vibrates", e);
            return UhidStatus.VIBRATION_UNKNOWN;
        }
    }

    private void reportUnlessGone(UhidDevice device, int state, int vibration) {
        if (!device.destroyed()) {
            report(device.id(), state, vibration);
        }
    }

    private void report(int id, int state, int vibration) {
        final UhidStatus status = new UhidStatus();
        status.id = id;
        status.state = state;
        status.vibration = vibration;
        client.send(status);
    }
}
