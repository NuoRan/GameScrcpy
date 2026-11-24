package com.gamescrcpy.server.wrappers;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import com.gamescrcpy.server.Log;
import java.io.ByteArrayOutputStream;
import java.io.PrintStream;
import java.nio.charset.StandardCharsets;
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

    @Test
    void r10EveryPlatformPartThatIsMissingIsTriedOnItsOwn() {
        final List<String> tried = new ArrayList<>();
        final boolean controller = ProcessEnvironment.attempt("the configuration controller", "samsung SM-G991B",
                () -> {
                    tried.add("controller");
                    throw new NoSuchMethodException("mConfigurationController");
                });
        final boolean bindData = ProcessEnvironment.attempt("the bound application info", "samsung SM-G991B",
                () -> {
                    tried.add("bindData");
                    throw new IllegalStateException("no AppBindData");
                });
        final boolean application = ProcessEnvironment.attempt("the application object", "samsung SM-G991B",
                () -> tried.add("application"));
        assertFalse(controller);
        assertFalse(bindData);
        assertTrue(application);
        assertEquals(List.of("controller", "bindData", "application"), tried);
    }

    @Test
    void r10TheWarningNamesThePartThePhoneAndTheReason() {
        Log.setMinimum(Log.Level.INFO);
        final PrintStream original = System.err;
        final ByteArrayOutputStream captured = new ByteArrayOutputStream();
        System.setErr(new PrintStream(captured, true, StandardCharsets.UTF_8));
        try {
            ProcessEnvironment.attempt("the bound application info", "ONYX Boox Palma", () -> {
                throw new NoSuchFieldException("mBoundApplication");
            });
        } finally {
            System.setErr(original);
        }
        final String warning = captured.toString(StandardCharsets.UTF_8);
        assertTrue(warning.startsWith("GSLOG W "), warning);
        assertTrue(warning.contains("the bound application info"), warning);
        assertTrue(warning.contains("ONYX Boox Palma"), warning);
        assertTrue(warning.contains("NoSuchFieldException"), warning);
    }

    @Test
    void r11ThePartsThatWereMissingAreRememberedOnceAndCarriedIntoWhatNeedsThem() {
        ProcessEnvironment.resetForTest();
        assertTrue(ProcessEnvironment.missingParts().isEmpty());
        ProcessEnvironment.attempt("the system context", "Xiaomi 23113RKC6C", () -> {
            throw new NoSuchMethodException("getSystemContext");
        });
        ProcessEnvironment.attempt("the system context", "Xiaomi 23113RKC6C", () -> {
            throw new NoSuchMethodException("getSystemContext");
        });
        ProcessEnvironment.attempt("the configuration controller", "Xiaomi 23113RKC6C", () -> {
            throw new ClassNotFoundException("android.app.ConfigurationController");
        });
        assertEquals(List.of("the system context", "the configuration controller"), ProcessEnvironment.missingParts());

        final PlatformException problem = ProcessEnvironment.contextProblem("the clipboard needs a context");
        assertTrue(problem.getMessage().contains("platform layer"), problem.getMessage());
        assertTrue(problem.getMessage().contains("the system context"), problem.getMessage());
        assertTrue(problem.getMessage().contains("the clipboard needs a context"), problem.getMessage());
        ProcessEnvironment.resetForTest();
    }

    @Test
    void r11APhoneWhosePlatformLayerIsWholeSaysNothingAboutIt() {
        ProcessEnvironment.resetForTest();
        assertTrue(ProcessEnvironment.attempt("the bound application info", "Google Pixel 8", () -> {
        }));
        assertTrue(ProcessEnvironment.missingParts().isEmpty());
    }
}
