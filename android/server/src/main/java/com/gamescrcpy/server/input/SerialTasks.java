package com.gamescrcpy.server.input;

import com.gamescrcpy.server.Log;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.function.Consumer;

public final class SerialTasks {

    private final BlockingQueue<Runnable> tasks = new LinkedBlockingQueue<>();
    private final AtomicInteger pending = new AtomicInteger();
    private final String name;
    private final Consumer<String> failed;
    private final Thread worker;

    public SerialTasks(String name, Consumer<String> failed) {
        this.name = name;
        this.failed = failed;
        this.worker = new Thread(this::work, name);
        worker.setDaemon(true);
        worker.start();
    }

    public boolean busy() {
        return pending.get() > 0;
    }

    public void submit(Runnable task) {
        pending.incrementAndGet();
        tasks.add(task);
    }

    public boolean alive() {
        return worker.isAlive();
    }

    private void work() {
        while (true) {
            final Runnable task;
            try {
                task = tasks.take();
            } catch (InterruptedException e) {
                return;
            }
            try {
                task.run();
            } catch (RuntimeException | Error e) {
                final String message = "a task of " + name + " stopped with " + e + "; the tasks after it still run";
                Log.w(message, e);
                failed.accept(message);
            } finally {
                pending.decrementAndGet();
            }
        }
    }
}
