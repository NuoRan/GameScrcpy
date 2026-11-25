package com.gamescrcpy.server.device;

import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.protocol.Messages.RequestStorage;
import com.gamescrcpy.protocol.Messages.Storage;
import com.gamescrcpy.protocol.Messages.StorageVolume;
import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.ThreadPriority;
import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public final class StorageService implements AutoCloseable {

    public interface Platform {
        List<StorageVolume> volumes() throws BulkRequests.Failure;
    }

    private final Platform platform;
    private final BulkRequests bulk;
    private final ExecutorService readings = Executors.newSingleThreadExecutor(runnable -> {
        final Thread thread = new Thread(ThreadPriority.atDefault(runnable), "gs-storage");
        thread.setDaemon(true);
        return thread;
    });

    public StorageService(Platform platform, BulkRequests bulk) {
        this.platform = platform;
        this.bulk = bulk;
    }

    public void read(RequestStorage request) {
        final long requestId = request.requestId;
        bulk.submit(requestId, readings, () -> answered(requestId, platform.volumes()));
    }

    @Override
    public void close() {
        readings.shutdownNow();
    }

    private static Storage answered(long requestId, List<StorageVolume> volumes) throws BulkRequests.Failure {
        if (volumes.size() > Storage.MAX_VOLUMES) {
            throw new BulkRequests.Failure(ErrorCode.INTERNAL_ERROR,
                    "the phone reported " + volumes.size() + " volumes, more than a phone has");
        }
        final Storage storage = new Storage();
        storage.requestId = requestId;
        for (StorageVolume volume : volumes) {
            storage.volumes.add(volume);
        }
        if (!storage.isValid()) {
            throw new BulkRequests.Failure(ErrorCode.INTERNAL_ERROR,
                    "the phone reported the same volume twice");
        }
        Log.d("storage request " + requestId + " answered with " + storage.volumes.size() + " volumes");
        return storage;
    }
}