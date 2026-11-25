package com.gamescrcpy.server.audio;

import android.annotation.SuppressLint;
import android.media.AudioFormat;
import android.media.AudioRecord;
import android.media.AudioTimestamp;
import android.media.MediaRecorder;
import android.os.Build;
import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.server.wrappers.ProcessEnvironment;

final class AudioCapture implements AutoCloseable {

    static final int SAMPLE_RATE = 48_000;
    static final int CHANNELS = 2;
    static final int BYTES_PER_FRAME = CHANNELS * 2;
    static final int MAX_READ_BYTES = 960 * BYTES_PER_FRAME;

    private final AudioRecord record;
    private final AudioPolicySink policy;
    private final AudioTimestamp timestamp = new AudioTimestamp();
    private long framesRead;

    AudioCapture(boolean microphone, boolean duplicate) throws AudioException {
        final AudioFormat format = new AudioFormat.Builder()
                .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                .setSampleRate(SAMPLE_RATE)
                .setChannelMask(AudioFormat.CHANNEL_IN_STEREO)
                .build();
        AudioPolicySink sink = null;
        try {
            final AudioRecord built;
            if (duplicate && !microphone && Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                sink = new AudioPolicySink(format);
                built = sink.open();
            } else {
                built = openRecord(microphone, format);
            }
            record = built;
        } catch (AudioException | RuntimeException e) {
            if (sink != null) {
                sink.close();
            }
            throw e;
        }
        policy = sink;
        try {
            record.startRecording();
        } catch (RuntimeException e) {
            record.release();
            closePolicy();
            throw new AudioException(ErrorCode.AUDIO_CAPTURE_FAILED,
                    microphone ? "cannot start capturing the microphone" : "cannot start capturing the audio output",
                    e);
        }
        if (record.getRecordingState() != AudioRecord.RECORDSTATE_RECORDING) {
            record.release();
            closePolicy();
            throw new AudioException(ErrorCode.AUDIO_CAPTURE_FAILED,
                    microphone ? "the microphone did not start recording" : "the audio output did not start recording");
        }
    }

    @SuppressLint({"MissingPermission", "WrongConstant"})
    private static AudioRecord openRecord(boolean microphone, AudioFormat format) throws AudioException {
        final AudioRecord.Builder builder = new AudioRecord.Builder()
                .setAudioSource(microphone ? MediaRecorder.AudioSource.MIC : MediaRecorder.AudioSource.REMOTE_SUBMIX)
                .setAudioFormat(format);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S && ProcessEnvironment.context() != null) {
            builder.setContext(ProcessEnvironment.context());
        }
        final int minimum = AudioRecord.getMinBufferSize(SAMPLE_RATE, AudioFormat.CHANNEL_IN_STEREO,
                AudioFormat.ENCODING_PCM_16BIT);
        if (minimum > 0) {
            builder.setBufferSizeInBytes(8 * minimum);
        }
        try {
            return builder.build();
        } catch (RuntimeException e) {
            throw failureFor(microphone, e);
        }
    }

    static AudioException failureFor(boolean microphone, RuntimeException e) {
        final String what = microphone ? "the microphone" : "the phone's sound";
        if (e instanceof SecurityException) {
            return new AudioException(ErrorCode.PERMISSION_DENIED, what + " is not allowed for this process", e);
        }
        if (e instanceof UnsupportedOperationException) {
            return new AudioException(ErrorCode.UNSUPPORTED_ANDROID, "this phone cannot capture " + what, e);
        }
        return new AudioException(ErrorCode.AUDIO_CAPTURE_FAILED, "cannot open " + what + " for capture", e);
    }

    private void closePolicy() {
        if (policy != null) {
            policy.close();
        }
    }

    int read(byte[] buffer, int length) {
        final int read = record.read(buffer, 0, Math.min(length, MAX_READ_BYTES));
        if (read > 0) {
            framesRead += read / BYTES_PER_FRAME;
        }
        return read;
    }

    long captureTimeUs(long frame) {
        if (record.getTimestamp(timestamp, AudioTimestamp.TIMEBASE_MONOTONIC) == AudioRecord.SUCCESS) {
            return (timestamp.nanoTime + (frame - timestamp.framePosition) * 1_000_000_000L / SAMPLE_RATE) / 1000;
        }
        return System.nanoTime() / 1000 - (framesRead - frame) * 1_000_000L / SAMPLE_RATE;
    }

    void stop() {
        try {
            record.stop();
        } catch (IllegalStateException ignored) {
        }
    }

    @Override
    public void close() {
        record.release();
        closePolicy();
    }
}
