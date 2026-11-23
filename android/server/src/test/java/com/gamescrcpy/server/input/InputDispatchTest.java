package com.gamescrcpy.server.input;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import com.gamescrcpy.protocol.Enums.KeyAction;
import com.gamescrcpy.protocol.Messages.BackOrScreenOn;
import com.gamescrcpy.protocol.Messages.Key;
import com.gamescrcpy.protocol.Messages.Scroll;
import com.gamescrcpy.protocol.Messages.Text;
import com.gamescrcpy.protocol.Messages.TouchFrame;
import java.util.ArrayList;
import java.util.List;
import org.junit.jupiter.api.Test;

class InputDispatchTest {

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

    private InputDispatch refused() {
        return new InputDispatch(null, "the phone does not take injected input: no InputManager",
                problems::add);
    }

    private InputDispatch onPhone() {
        return new InputDispatch(new Phone(), "the phone does not take injected input",
                problems::add);
    }

    @Test
    void r11EveryKindOfInputTellsTheComputerOnceThatThePhoneTakesNone() {
        final InputDispatch input = refused();
        assertFalse(input.available());

        final Key key = new Key();
        key.action = KeyAction.DOWN;
        input.touch(new TouchFrame());
        input.key(key);
        input.text(new Text());
        input.scroll(new Scroll());
        input.backOrScreenOn(new BackOrScreenOn());
        input.releaseAll();

        assertEquals(List.of("the phone does not take injected input: no InputManager"), problems);
    }

    @Test
    void r11AReconnectedSessionIsToldAgainAndThenOnlyOnce() {
        final InputDispatch input = refused();

        input.connected();
        input.connected();
        input.key(new Key());

        assertEquals(2, problems.size());
    }

    @Test
    void r11AnAvailablePhoneTakesEveryInputAndSaysNothing() {
        final Phone phone = new Phone();
        final InputDispatch input = new InputDispatch(phone, "unused", problems::add);
        assertTrue(input.available());

        input.connected();
        input.touch(new TouchFrame());
        final Key key = new Key();
        key.action = KeyAction.DOWN;
        input.key(key);
        input.text(new Text());
        input.scroll(new Scroll());
        input.backOrScreenOn(new BackOrScreenOn());
        input.releaseAll();

        assertEquals(List.of("touch", "key", "text", "scroll", "back", "release"), phone.calls);
        assertTrue(problems.isEmpty());
    }
}