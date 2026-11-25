package com.gamescrcpy.server.input;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import com.gamescrcpy.protocol.Constants;
import com.gamescrcpy.protocol.Enums.KeyAction;
import com.gamescrcpy.protocol.Messages.BackOrScreenOn;
import com.gamescrcpy.protocol.Messages.Key;
import com.gamescrcpy.protocol.Messages.Scroll;
import com.gamescrcpy.protocol.Messages.Text;
import com.gamescrcpy.protocol.Messages.TouchFrame;
import java.util.ArrayList;
import java.util.List;
import org.junit.jupiter.api.Test;

class InputCapabilityTest {

    private static final class Phone implements InputDispatch.Target {
        final List<String> calls = new ArrayList<>();

        @Override
        public void touch(TouchFrame frame) {
            calls.add("touch");
        }

        @Override
        public void key(Key message) {
            calls.add("key");
        }

        @Override
        public void text(Text message) {
            calls.add("text");
        }

        @Override
        public void scroll(Scroll message) {
            calls.add("scroll");
        }

        @Override
        public void backOrScreenOn(BackOrScreenOn message) {
            calls.add("back");
        }

        @Override
        public void releaseAll() {
            calls.add("release");
        }
    }

    private final List<String> problems = new ArrayList<>();

    @Test
    void r12APhoneWithoutAnInjectorSaysItTakesNoInput() {
        final InputDispatch refused = new InputDispatch(null, "no injector", problems::add);
        assertFalse(refused.available());
        assertEquals(0, refused.capabilities() & Constants.CAPABILITY_INPUT);
        assertEquals(0, refused.capabilities() & Constants.CAPABILITY_TEXT);

        final InputDispatch working = new InputDispatch(new Phone(), "no injector", problems::add);
        assertTrue(working.available());
        assertEquals(Constants.CAPABILITY_INPUT, working.capabilities() & Constants.CAPABILITY_INPUT);
        assertEquals(Constants.CAPABILITY_TEXT, working.capabilities() & Constants.CAPABILITY_TEXT);
    }

    @Test
    void r12EveryInputOnAPhoneWithoutAnInjectorIsToldOnceAndThenDropped() {
        final InputDispatch refused = new InputDispatch(null, "the phone does not take injected input", problems::add);
        final Key key = new Key();
        key.action = KeyAction.DOWN;
        refused.connected();
        refused.touch(new TouchFrame());
        refused.key(key);
        refused.text(new Text());
        refused.scroll(new Scroll());
        refused.backOrScreenOn(new BackOrScreenOn());
        refused.releaseAll();

        assertEquals(List.of("the phone does not take injected input"), problems);
    }
}