package com.gamescrcpy.server.uhid;

import com.gamescrcpy.protocol.Messages.UhidCreate;
import com.gamescrcpy.protocol.Messages.UhidOutput;
import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.ThreadPriority;
import java.io.IOException;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

final class UhidDevice {

    static final int MOST_OUTPUT_BYTES = 512;

    private static final int READ_BUFFER_SIZE = 8192;

    private final int id;
    private final UhidFile file;
    private final HidDescriptor descriptor;
    private final Map<Integer, byte[]> features;
    private final UhidManager.Client client;
    private final UhidManager.Failures failures;
    private volatile boolean destroyed;
    private final Object gone = new Object();
    private final List<Runnable> goneListeners = new ArrayList<>();
    private int lastReportSize;
    private byte lastReportId;
    private boolean failureReported;

    private UhidDevice(int id, UhidFile file, HidDescriptor descriptor, Map<Integer, byte[]> features,
                       UhidManager.Client client, UhidManager.Failures failures) {
        this.id = id;
        this.file = file;
        this.descriptor = descriptor;
        this.features = features;
        this.client = client;
        this.failures = failures;
    }

    static UhidDevice create(UhidFile.Opener opener, UhidCreate message, Map<Integer, byte[]> features,
                             UhidManager.Client client, UhidManager.Failures failures) throws IOException {
        final UhidFile file = opener.open();
        final HidDescriptor descriptor;
        try {
            descriptor = new HidDescriptor(message.reportDescriptor);
            file.write(UhidEvents.create2(message.name, message.bus, message.vendorId, message.productId,
                    message.reportDescriptor));
        } catch (IOException | RuntimeException e) {
            file.close();
            throw e;
        }
        final UhidDevice device = new UhidDevice(message.id, file, descriptor, new HashMap<>(features), client,
                failures);
        return device;
    }

    void start() {
        final Thread reader = new Thread(ThreadPriority.atDefault(this::readEvents), "gs-uhid-" + id);
        reader.setDaemon(true);
        reader.start();
    }

    int id() {
        return id;
    }

    boolean destroyed() {
        return destroyed;
    }

    void whenGone(Runnable told) {
        synchronized (gone) {
            if (destroyed) {
                told.run();
                return;
            }
            goneListeners.add(told);
        }
    }

    private void markGone() {
        destroyed = true;
        final List<Runnable> told;
        synchronized (gone) {
            told = List.copyOf(goneListeners);
            goneListeners.clear();
        }
        for (Runnable each : told) {
            each.run();
        }
    }

    void input(byte[] report) {
        if (destroyed) {
            return;
        }
        try {
            file.write(UhidEvents.input2(report));
            lastReportSize = report.length;
            lastReportId = report.length > 0 ? report[0] : 0;
        } catch (IOException e) {
            failed(e);
        }
    }

    void release() {
        if (lastReportSize == 0 || descriptor.gamepad()) {
            return;
        }
        final byte[] released = new byte[lastReportSize];
        if (descriptor.numbered()) {
            released[0] = lastReportId;
        }
        try {
            file.write(UhidEvents.input2(released));
        } catch (IOException e) {
            Log.w("cannot release UHID device " + id, e);
        }
    }

    void destroy() {
        markGone();
        try {
            file.write(UhidEvents.destroy());
        } catch (IOException e) {
            Log.w("cannot destroy UHID device " + id, e);
        } finally {
            file.close();
        }
    }

    private void readEvents() {
        final byte[] buffer = new byte[READ_BUFFER_SIZE];
        try {
            while (true) {
                final int size = file.read(buffer);
                if (size < 0) {
                    throw new IOException("the kernel closed the device");
                }
                answer(buffer, size);
            }
        } catch (IOException | RuntimeException e) {
            failed(e);
        }
    }

    private void failed(Exception cause) {
        if (destroyed) {
            return;
        }
        markGone();
        Log.w("UHID device " + id + " stopped working", cause);
        try {
            file.close();
        } catch (RuntimeException e) {
            Log.w("cannot close UHID device " + id, e);
        }
        if (!failureReported) {
            failureReported = true;
            failures.failed(id, "the phone dropped the " + describe() + ": " + cause.getMessage());
        }
    }

    private String describe() {
        return descriptor.gamepad() ? "gamepad" : "device";
    }

    private void answer(byte[] event, int size) throws IOException {
        if (size < UhidEvents.TYPE_SIZE) {
            return;
        }
        switch (UhidEvents.type(event)) {
            case UhidEvents.OUTPUT -> output(event, size);
            case UhidEvents.GET_REPORT -> getReport(event, size);
            case UhidEvents.SET_REPORT -> setReport(event, size);
            default -> {
            }
        }
    }

    private void output(byte[] event, int size) {
        if (size < UhidEvents.OUTPUT_EVENT_SIZE) {
            return;
        }
        final byte[] data = UhidEvents.outputData(event);
        if (data.length > MOST_OUTPUT_BYTES) {
            Log.w("UHID device " + id + " sent an output report of " + data.length + " bytes, more than the client takes");
            return;
        }
        final UhidOutput output = new UhidOutput();
        output.id = id;
        output.data = data;
        client.send(output);
    }

    private void getReport(byte[] event, int size) throws IOException {
        if (size < UhidEvents.REPORT_REQUEST_SIZE) {
            return;
        }
        final int request = UhidEvents.requestId(event);
        final byte[] report = UhidEvents.reportType(event) == UhidEvents.FEATURE_REPORT
                ? featureReport(UhidEvents.reportNumber(event))
                : null;
        file.write(report != null
                ? UhidEvents.getReportReply(request, 0, report)
                : UhidEvents.getReportReply(request, UhidEvents.EIO, new byte[0]));
    }

    private byte[] featureReport(int number) {
        final byte[] given = features.get(number);
        return given != null ? given.clone() : descriptor.featureReport(number);
    }

    private void setReport(byte[] event, int size) throws IOException {
        if (size < UhidEvents.REPORT_REQUEST_SIZE) {
            return;
        }
        file.write(UhidEvents.setReportReply(UhidEvents.requestId(event), 0));
    }
}
