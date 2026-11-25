package com.gamescrcpy.server.wrappers;

import android.content.Context;
import android.os.Environment;
import android.os.StatFs;
import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.protocol.Enums.StorageKind;
import com.gamescrcpy.protocol.Messages.StorageVolume;
import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.device.BulkRequests;
import com.gamescrcpy.server.device.StorageService;
import java.io.File;
import java.util.ArrayList;
import java.util.List;

public final class Volumes implements StorageService.Platform {

    private final File data;
    private final File[] external;

    private Volumes(File data, File[] external) {
        this.data = data;
        this.external = external;
    }

    public static Volumes create() throws PlatformException {
        final Context context = ProcessEnvironment.context();
        if (context == null) {
            throw ProcessEnvironment.contextProblem("the storage amounts need a context");
        }
        final File data = Environment.getDataDirectory();
        if (data == null) {
            throw new PlatformException("the phone does not say where its internal storage is");
        }
        File[] external = null;
        try {
            external = context.getExternalFilesDirs(null);
        } catch (RuntimeException e) {
            Log.w("the removable storage of this phone cannot be listed: " + e);
        }
        return new Volumes(data, external);
    }

    @Override
    public List<StorageVolume> volumes() throws BulkRequests.Failure {
        final List<StorageVolume> found = new ArrayList<>(2);
        found.add(volume(StorageKind.INTERNAL, data));
        final File card = removable();
        if (card != null) {
            found.add(volume(StorageKind.REMOVABLE, card));
        }
        return found;
    }

    private File removable() {
        if (external == null) {
            return null;
        }
        final String internal = data.getAbsolutePath();
        for (File folder : external) {
            if (folder == null) {
                continue;
            }
            final String path = folder.getAbsolutePath();
            if (path.equals(internal) || path.startsWith(internal + "/")) {
                continue;
            }
            final File root = rootOf(folder);
            if (root != null) {
                return root;
            }
        }
        return null;
    }

    private static File rootOf(File folder) {
        final String state = Environment.getExternalStorageState(folder);
        if (!Environment.MEDIA_MOUNTED.equals(state)) {
            return null;
        }
        File root = null;
        for (File up = folder; up != null && Environment.isExternalStorageRemovable(up); up = up.getParentFile()) {
            root = up;
        }
        return root;
    }

    private static StorageVolume volume(StorageKind kind, File path) throws BulkRequests.Failure {
        final StatFs stat;
        try {
            stat = new StatFs(path.getAbsolutePath());
        } catch (RuntimeException e) {
            throw new BulkRequests.Failure(ErrorCode.INTERNAL_ERROR,
                    "the " + kind.specName() + " storage cannot be measured: " + e, e);
        }
        final StorageVolume volume = new StorageVolume();
        volume.kind = kind;
        volume.totalBytes = stat.getTotalBytes();
        volume.freeBytes = stat.getAvailableBytes();
        return volume;
    }
}