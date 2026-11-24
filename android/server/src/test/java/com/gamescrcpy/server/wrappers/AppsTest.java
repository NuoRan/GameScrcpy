package com.gamescrcpy.server.wrappers;

import static org.junit.jupiter.api.Assertions.assertEquals;

import java.util.List;
import java.util.OptionalInt;
import org.junit.jupiter.api.Test;

class AppsTest {

    @Test
    void r11ATaskWhoseDisplayCannotBeReadIsNotCountedOnTheFirstDisplay() {
        final List<Apps.TaskOnDisplay> shown = List.of(
                new Apps.TaskOnDisplay(OptionalInt.empty(), "com.example/com.example.Main", "unknown"),
                new Apps.TaskOnDisplay(OptionalInt.of(0), "com.other/com.other.Main", "0,0,1080,2400"));
        assertEquals("after starting: a task whose display cannot be read shows com.example/com.example.Main in "
                + "unknown", Apps.topTaskLine(0, "after starting", shown));
    }

    @Test
    void r11TheFirstTaskOfTheAskedDisplayIsTheOneThatIsReported() {
        final List<Apps.TaskOnDisplay> shown = List.of(
                new Apps.TaskOnDisplay(OptionalInt.of(3), "com.example/com.example.Main", "0,0,1080,2400"),
                new Apps.TaskOnDisplay(OptionalInt.of(3), "com.second/com.second.Main", "0,0,1080,2400"));
        assertEquals("after starting: display 3 shows com.example/com.example.Main in 0,0,1080,2400",
                Apps.topTaskLine(3, "after starting", shown));
    }

    @Test
    void r11ADisplayWithNoTaskOfItsOwnSaysSo() {
        final List<Apps.TaskOnDisplay> shown =
                List.of(new Apps.TaskOnDisplay(OptionalInt.of(0), "com.other/com.other.Main", "0,0,1080,2400"));
        assertEquals("after starting: display 3 shows no task", Apps.topTaskLine(3, "after starting", shown));
        assertEquals("after starting: display 3 shows no task", Apps.topTaskLine(3, "after starting", List.of()));
    }
}
