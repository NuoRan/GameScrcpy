package com.gamescrcpy.server.input;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;
import org.junit.jupiter.api.Test;

class SerialTasksTest {

    @Test
    void r11ATaskThatThrowsLeavesTheWorkerAliveAndTheNextTaskRuns() throws InterruptedException {
        final List<String> failures = new ArrayList<>();
        final SerialTasks tasks = new SerialTasks("gs-text-test", failures::add);
        final CountDownLatch ran = new CountDownLatch(1);
        final AtomicInteger later = new AtomicInteger();
        tasks.submit(() -> {
            throw new IllegalStateException("the keyboard mapping broke");
        });
        tasks.submit(() -> {
            later.incrementAndGet();
            ran.countDown();
        });
        assertTrue(ran.await(5, TimeUnit.SECONDS), "the task after the failure never ran");
        assertEquals(1, later.get());
        assertTrue(tasks.alive());
        assertEquals(1, failures.size());
        assertTrue(failures.get(0).contains("the keyboard mapping broke"));
        assertTrue(failures.get(0).contains("gs-text-test"));
        final long deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(5);
        while (tasks.busy() && System.nanoTime() < deadline) {
            Thread.onSpinWait();
        }
        assertFalse(tasks.busy(), "a task that threw is still counted as pending");
    }

    @Test
    void r11EveryTaskThatThrowsIsReportedAndTheQueueKeepsDraining() throws InterruptedException {
        final List<String> failures = new ArrayList<>();
        final SerialTasks tasks = new SerialTasks("gs-text-test", failures::add);
        final CountDownLatch ran = new CountDownLatch(1);
        tasks.submit(() -> {
            throw new IllegalArgumentException("first");
        });
        tasks.submit(() -> {
            throw new IllegalArgumentException("second");
        });
        tasks.submit(ran::countDown);
        assertTrue(ran.await(5, TimeUnit.SECONDS), "the queue stopped after two failures");
        assertEquals(2, failures.size());
        assertTrue(failures.get(0).contains("first"));
        assertTrue(failures.get(1).contains("second"));
        assertTrue(tasks.alive());
    }
}
