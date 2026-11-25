package com.gamescrcpy.server.audio;

import android.annotation.SuppressLint;
import android.media.MediaCodec;
import android.media.MediaFormat;
import com.gamescrcpy.protocol.Enums.AudioCodec;
import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.protocol.Messages.AudioSessionInfo;
import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.MediaClock;
import com.gamescrcpy.server.ThreadPriority;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;

final class AudioStreamer {

    private static final long STOP_WAIT_MILLIS = 2_000;

    interface FailureListener {
        void failed(ErrorCode code, String message);
    }

    private final AudioPackets packets;
    private final int session;
    private final int bitrate;
    private final boolean microphone;
    private final boolean duplicate;
    private final AudioCodecs.Choice choice;
    private final FailureListener listener;
    private final CaptureTimes captureTimes = new CaptureTimes(AudioCapture.SAMPLE_RATE);
    private final AtomicBoolean ended = new AtomicBoolean();
    private AudioCapture capture;
    private MediaCodec codec;
    private Thread feeder;
    private Thread sender;

    AudioStreamer(AudioPackets packets, int session, int bitrate, boolean microphone, boolean duplicate,
                  AudioCodecs.Choice choice, FailureListener listener) {
        this.packets = packets;
        this.session = session;
        this.bitrate = bitrate;
        this.microphone = microphone;
        this.duplicate = duplicate;
        this.choice = choice;
        this.listener = listener;
    }

    @SuppressLint("InlinedApi")
    void start() throws AudioException, IOException {
        try {
            capture = new AudioCapture(microphone, duplicate);
        } catch (RuntimeException e) {
            throw AudioCapture.failureFor(microphone, e);
        }
        try {
            if (!choice.raw()) {
                codec = openEncoder();
            }
        } catch (AudioException e) {
            release();
            throw e;
        } catch (RuntimeException e) {
            release();
            throw new AudioException(ErrorCode.ENCODER_FAILURE, "the audio encoder cannot be started", e);
        }
        final AudioSessionInfo info = new AudioSessionInfo();
        info.codec = choice.codec();
        info.sampleRate = AudioCapture.SAMPLE_RATE;
        info.channels = AudioCapture.CHANNELS;
        try {
            packets.session(session, info);
            if (choice.raw()) {
                packets.config(session, ByteBuffer.allocate(0));
            }
        } catch (IOException e) {
            release();
            throw e;
        }
        Log.i("audio session " + session + ": " + choice.codec().specName() + " " + AudioCapture.SAMPLE_RATE + " Hz, "
                + AudioCapture.CHANNELS + " channels, " + (choice.raw() ? "uncompressed" : bitrate + " bps")
                + (microphone ? ", microphone" : "") + (duplicate ? ", the phone keeps playing" : ""));
        feeder = new Thread(this::feed, "gs-audio-in");
        sender = new Thread(this::send, "gs-audio-out");
        feeder.start();
        if (codec != null) {
            sender.start();
        }
    }

    @SuppressLint("InlinedApi")
    private MediaCodec openEncoder() throws AudioException {
        try {
            final MediaCodec encoder = MediaCodec.createByCodecName(choice.encoders().get(0));
            final MediaFormat format = MediaFormat.createAudioFormat(choice.mimeType(),
                    AudioCapture.SAMPLE_RATE, AudioCapture.CHANNELS);
            format.setInteger(MediaFormat.KEY_BIT_RATE, bitrate);
            encoder.configure(format, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE);
            encoder.start();
            return encoder;
        } catch (IOException | RuntimeException e) {
            throw new AudioException(ErrorCode.ENCODER_FAILURE,
                    "no " + choice.codec().specName() + " encoder: " + e.getMessage(), e);
        }
    }

    void stop() {
        if (ended.compareAndSet(false, true)) {
            halt();
        }
        join(feeder);
        join(sender);
        release();
    }

    private void fail(ErrorCode code, String message) {
        if (ended.compareAndSet(false, true)) {
            halt();
            listener.failed(code, message);
        }
    }

    private void halt() {
        if (capture != null) {
            capture.stop();
        }
        if (codec != null) {
            try {
                codec.stop();
            } catch (IllegalStateException ignored) {
            }
        }
    }

    private void feed() {
        ThreadPriority.raise(ThreadPriority.AUDIO);
        long frame = 0;
        final byte[] pcm = new byte[AudioCapture.MAX_READ_BYTES];
        try {
            while (!ended.get()) {
                final int read = capture.read(pcm, pcm.length);
                if (read <= 0) {
                    fail(ErrorCode.AUDIO_CAPTURE_FAILED, "the audio capture stopped (read returned " + read + ")");
                    return;
                }
                captureTimes.add(frame, capture.captureTimeUs(frame));
                if (codec == null) {
                    final long pts = Math.max(captureTimes.at(frame), 0);
                    packets.frame(session, pts, MediaClock.encodeDelayUs(pts, MediaClock.nowUs()),
                            ByteBuffer.wrap(pcm, 0, read));
                } else {
                    int offset = 0;
                    while (offset < read) {
                        final int index = codec.dequeueInputBuffer(-1);
                        final ByteBuffer buffer = codec.getInputBuffer(index);
                        if (buffer == null || buffer.remaining() <= 0) {
                            fail(ErrorCode.ENCODER_FAILURE, "the audio encoder has no input buffer");
                            return;
                        }
                        final int size = Math.min(read - offset, buffer.remaining());
                        buffer.put(pcm, offset, size);
                        codec.queueInputBuffer(index, 0, size,
                                positionUs(frame + offset / AudioCapture.BYTES_PER_FRAME), 0);
                        offset += size;
                    }
                }
                frame += read / AudioCapture.BYTES_PER_FRAME;
            }
        } catch (IllegalStateException e) {
            fail(codec == null ? ErrorCode.AUDIO_CAPTURE_FAILED : ErrorCode.ENCODER_FAILURE,
                    (codec == null ? "the audio capture failed: " : "the audio encoder failed: ") + e.getMessage());
        } catch (IOException e) {
            fail(ErrorCode.CHANNEL_UNAVAILABLE, "the audio channel closed: " + e.getMessage());
        } catch (RuntimeException e) {
            fail(ErrorCode.INTERNAL_ERROR, "the audio capture failed: " + e);
        }
    }

    private void send() {
        ThreadPriority.raise(ThreadPriority.AUDIO);
        final MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
        long previousPts = Long.MIN_VALUE;
        try {
            while (!ended.get()) {
                final int index = codec.dequeueOutputBuffer(info, -1);
                if (index < 0) {
                    continue;
                }
                final long readyUs = MediaClock.nowUs();
                final ByteBuffer data = codec.getOutputBuffer(index);
                if (data != null) {
                    data.limit(info.offset + info.size);
                    data.position(info.offset);
                }
                if (data != null && (info.flags & MediaCodec.BUFFER_FLAG_CODEC_CONFIG) != 0) {
                    final ByteBuffer head;
                    try {
                        head = choice.codec() == AudioCodec.OPUS ? OpusHeader.find(data) : data.slice();
                    } catch (IOException e) {
                        fail(ErrorCode.ENCODER_FAILURE, "the " + choice.codec().specName()
                                + " encoder's configuration is not understood: " + e.getMessage());
                        return;
                    }
                    packets.config(session, head);
                } else if (data != null && info.size > 0) {
                    final long sample = info.presentationTimeUs * AudioCapture.SAMPLE_RATE / 1_000_000L;
                    final long pts = Math.max(captureTimes.at(sample), previousPts + 1);
                    previousPts = pts;
                    packets.frame(session, pts, MediaClock.encodeDelayUs(pts, readyUs), data);
                }
                codec.releaseOutputBuffer(index, false);
            }
        } catch (IllegalStateException e) {
            fail(ErrorCode.ENCODER_FAILURE, "the audio encoder failed: " + e.getMessage());
        } catch (IOException e) {
            fail(ErrorCode.CHANNEL_UNAVAILABLE, "the audio channel closed: " + e.getMessage());
        } catch (RuntimeException e) {
            fail(ErrorCode.INTERNAL_ERROR, "the audio sender failed: " + e);
        }
    }

    private static long positionUs(long frame) {
        return frame * 1_000_000L / AudioCapture.SAMPLE_RATE;
    }

    private static void join(Thread thread) {
        if (thread == null) {
            return;
        }
        final long deadline = System.nanoTime() + TimeUnit.MILLISECONDS.toNanos(STOP_WAIT_MILLIS);
        boolean interrupted = false;
        while (thread.isAlive()) {
            final long remaining = deadline - System.nanoTime();
            if (remaining <= 0) {
                Log.w("an audio thread did not stop within " + STOP_WAIT_MILLIS + " ms");
                break;
            }
            try {
                TimeUnit.NANOSECONDS.timedJoin(thread, remaining);
            } catch (InterruptedException e) {
                interrupted = true;
            }
        }
        if (interrupted) {
            Thread.currentThread().interrupt();
        }
    }

    private void release() {
        if (codec != null) {
            codec.release();
            codec = null;
        }
        if (capture != null) {
            capture.close();
            capture = null;
        }
    }
}
