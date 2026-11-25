package com.gamescrcpy.server.device;

import static org.junit.jupiter.api.Assertions.assertEquals;

import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.protocol.Enums.NoticeTopic;
import java.util.ArrayList;
import java.util.List;
import org.junit.jupiter.api.Test;

class MissingPartsTest {

    private record Told(NoticeTopic topic, ErrorCode code, String message) {
    }

    private static final class Recorder implements MissingParts.Sink {
        final List<Told> told = new ArrayList<>();

        @Override
        public void report(NoticeTopic topic, ErrorCode code, String message) {
            told.add(new Told(topic, code, message));
        }
    }

    @Test
    void r11AMissingPartIsToldToTheComputerOnceWhenTheSessionOpens() {
        final Recorder recorder = new Recorder();
        final MissingParts parts = new MissingParts(recorder);
        parts.add(NoticeTopic.PART_APPS, ErrorCode.CHANNEL_UNAVAILABLE,
                "apps cannot be listed: no package manager", null);
        assertEquals(List.of(), recorder.told);
        parts.report();
        assertEquals(List.of(new Told(NoticeTopic.PART_APPS, ErrorCode.CHANNEL_UNAVAILABLE,
                "apps cannot be listed: no package manager")), recorder.told);
        parts.report();
        assertEquals(1, recorder.told.size());
    }

    @Test
    void r11AReconnectedSessionIsToldAgainWhatIsStillMissing() {
        final Recorder recorder = new Recorder();
        final MissingParts parts = new MissingParts(recorder);
        parts.add(NoticeTopic.PART_SETTINGS, ErrorCode.PERMISSION_DENIED,
                "the phone's settings cannot be read", null);
        parts.report();
        parts.beginSession();
        parts.report();
        assertEquals(2, recorder.told.size());
        assertEquals(recorder.told.get(0), recorder.told.get(1));
    }

    @Test
    void r11APartAddedAfterTheReportIsToldOnce() {
        final Recorder recorder = new Recorder();
        final MissingParts parts = new MissingParts(recorder);
        parts.add(NoticeTopic.PART_CLIPBOARD, ErrorCode.CHANNEL_UNAVAILABLE, "the clipboard cannot be reached", null);
        parts.report();
        parts.add(NoticeTopic.PART_DISPLAY, ErrorCode.CHANNEL_UNAVAILABLE, "display 3 cannot be read", null);
        parts.report();
        assertEquals(2, recorder.told.size());
        assertEquals(new Told(NoticeTopic.PART_DISPLAY, ErrorCode.CHANNEL_UNAVAILABLE, "display 3 cannot be read"),
                recorder.told.get(1));
        parts.report();
        assertEquals(2, recorder.told.size());
    }

    @Test
    void r12EveryMissingPartIsToldWithItsOwnPartTopic() {
        final Recorder recorder = new Recorder();
        final MissingParts parts = new MissingParts(recorder);
        final List<NoticeTopic> topics = List.of(NoticeTopic.PART_CLIPBOARD, NoticeTopic.PART_SCREEN_POWER,
                NoticeTopic.PART_SCREEN_STATE, NoticeTopic.PART_ORIENTATION_LOCK, NoticeTopic.PART_SETTINGS,
                NoticeTopic.PART_SHOW_TOUCHES, NoticeTopic.PART_STAY_AWAKE, NoticeTopic.PART_FOREGROUND_APP,
                NoticeTopic.PART_APPS, NoticeTopic.PART_SCREENSHOTS, NoticeTopic.PART_BATTERY,
                NoticeTopic.PART_DISPLAY, NoticeTopic.PART_SYSTEM_PANEL);
        for (NoticeTopic topic : topics) {
            parts.add(topic, ErrorCode.CHANNEL_UNAVAILABLE, "no " + topic.specName(), null);
        }
        parts.report();
        assertEquals(topics.size(), recorder.told.size());
        for (int i = 0; i < topics.size(); ++i) {
            assertEquals(topics.get(i), recorder.told.get(i).topic());
            assertEquals("no " + topics.get(i).specName(), recorder.told.get(i).message());
        }

        parts.beginSession();
        parts.report();
        assertEquals(topics.size() * 2, recorder.told.size());
    }
}