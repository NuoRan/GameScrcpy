package com.gamescrcpy.server.wrappers;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.util.ArrayList;
import java.util.List;
import org.junit.jupiter.api.Test;

class ProcessEnvironmentTest {

    @Test
    void r10APlatformPartThatFailsIsSkippedAndTheRestIsStillFilled() {
        final List<String> filled = new ArrayList<>();
        final boolean bindData = ProcessEnvironment.attempt("the bound application info", "ONYX Boox Palma",
                () -> {
                    throw new NoSuchFieldException("mBoundApplication");
                });
        final boolean application = ProcessEnvironment.attempt("the application object", "ONYX Boox Palma",
                () -> filled.add("application"));
        assertFalse(bindData);
        assertTrue(application);
        assertEquals(List.of("application"), filled);
    }

    @Test
    void r10ALinkageErrorFromAPlatformPartIsSkippedToo() {
        final boolean controller = ProcessEnvironment.attempt("the configuration controller", "samsung SM-G991B",
                () -> {
                    throw new NoClassDefFoundError("android.app.ConfigurationController");
                });
        assertFalse(controller);
        assertTrue(ProcessEnvironment.attempt("the bound application info", "samsung SM-G991B", () -> {
        }));
    }
}
