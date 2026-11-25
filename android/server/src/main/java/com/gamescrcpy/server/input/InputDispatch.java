package com.gamescrcpy.server.input;

import com.gamescrcpy.protocol.Constants;
import com.gamescrcpy.protocol.Messages.BackOrScreenOn;
import com.gamescrcpy.protocol.Messages.Key;
import com.gamescrcpy.protocol.Messages.Scroll;
import com.gamescrcpy.protocol.Messages.Text;
import com.gamescrcpy.protocol.Messages.TouchFrame;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.function.Consumer;

public final class InputDispatch {

    public interface Target {
        void touch(TouchFrame frame);

        void key(Key message);

        void text(Text message);

        void scroll(Scroll message);

        void backOrScreenOn(BackOrScreenOn message);

        void releaseAll();
    }

    private final Target target;
    private final String problem;
    private final Consumer<String> report;
    private final AtomicBoolean told = new AtomicBoolean();

    public InputDispatch(Target target, String problem, Consumer<String> report) {
        this.target = target;
        this.problem = problem;
        this.report = report;
    }

    public boolean available() {
        return target != null;
    }

    public long capabilities() {
        return available() ? Constants.CAPABILITY_INPUT | Constants.CAPABILITY_TEXT : 0;
    }

    public void connected() {
        told.set(false);
        complain();
    }

    public void touch(TouchFrame frame) {
        if (target != null) {
            target.touch(frame);
        } else {
            complain();
        }
    }

    public void key(Key message) {
        if (target != null) {
            target.key(message);
        } else {
            complain();
        }
    }

    public void text(Text message) {
        if (target != null) {
            target.text(message);
        } else {
            complain();
        }
    }

    public void scroll(Scroll message) {
        if (target != null) {
            target.scroll(message);
        } else {
            complain();
        }
    }

    public void backOrScreenOn(BackOrScreenOn message) {
        if (target != null) {
            target.backOrScreenOn(message);
        } else {
            complain();
        }
    }

    public void releaseAll() {
        if (target != null) {
            target.releaseAll();
        } else {
            complain();
        }
    }

    private void complain() {
        if (target == null && told.compareAndSet(false, true)) {
            report.accept(problem);
        }
    }
}