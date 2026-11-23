package com.gamescrcpy.server.session;

import com.gamescrcpy.protocol.Message;
import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.transport.FrameEndpoint;
import java.io.IOException;

public final class ControlWriter {

    private FrameEndpoint endpoint;

    public synchronized void attach(FrameEndpoint control) {
        endpoint = control;
    }

    public synchronized void detach() {
        endpoint = null;
    }

    public synchronized boolean connected() {
        return endpoint != null;
    }

    public synchronized boolean write(Message message) {
        final FrameEndpoint target = endpoint;
        if (target == null) {
            return false;
        }
        try {
            target.write(message);
            return true;
        } catch (IOException e) {
            endpoint = null;
            Log.w("the control channel broke: " + message.type().specName() + " did not go out ("
                    + e.getMessage() + "); the session is closed", e);
            target.close();
            return false;
        }
    }
}