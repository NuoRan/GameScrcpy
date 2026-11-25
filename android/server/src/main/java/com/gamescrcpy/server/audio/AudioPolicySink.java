package com.gamescrcpy.server.audio;

import android.annotation.SuppressLint;
import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioManager;
import android.media.AudioRecord;
import android.os.Build;
import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.server.Log;
import com.gamescrcpy.server.wrappers.ProcessEnvironment;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;

@SuppressLint("PrivateApi")
final class AudioPolicySink {

    private static final int[] USAGES = {
            AudioAttributes.USAGE_ALARM,
            AudioAttributes.USAGE_ASSISTANCE_ACCESSIBILITY,
            AudioAttributes.USAGE_ASSISTANCE_NAVIGATION_GUIDANCE,
            AudioAttributes.USAGE_ASSISTANCE_SONIFICATION,
            AudioAttributes.USAGE_ASSISTANT,
            AudioAttributes.USAGE_GAME,
            AudioAttributes.USAGE_MEDIA,
            AudioAttributes.USAGE_NOTIFICATION,
            AudioAttributes.USAGE_NOTIFICATION_EVENT,
            AudioAttributes.USAGE_NOTIFICATION_RINGTONE,
            AudioAttributes.USAGE_UNKNOWN,
            AudioAttributes.USAGE_VOICE_COMMUNICATION,
            AudioAttributes.USAGE_VOICE_COMMUNICATION_SIGNALLING,
    };

    private final AudioFormat format;
    private Object policy;

    AudioPolicySink(AudioFormat format) {
        this.format = format;
    }

    @SuppressWarnings("JavaReflectionMemberAccess")
    AudioRecord open() throws AudioException {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) {
            throw new AudioException(ErrorCode.UNSUPPORTED_ANDROID,
                    "keeping the phone's sound while capturing needs Android 13");
        }
        final android.content.Context context = ProcessEnvironment.context();
        if (context == null) {
            throw new AudioException(ErrorCode.AUDIO_CAPTURE_FAILED,
                    "the platform layer has no context for the sound policy");
        }
        try {
            final Class<?> ruleClass = Class.forName("android.media.audiopolicy.AudioMixingRule");
            final Class<?> ruleBuilderClass = Class.forName("android.media.audiopolicy.AudioMixingRule$Builder");
            final Object ruleBuilder = ruleBuilderClass.getConstructor().newInstance();
            ruleBuilderClass.getMethod("setTargetMixRole", int.class)
                    .invoke(ruleBuilder, ruleClass.getField("MIX_ROLE_PLAYERS").getInt(null));
            final int matchUsage = ruleClass.getField("RULE_MATCH_ATTRIBUTE_USAGE").getInt(null);
            final Method addRule = ruleBuilderClass.getMethod("addMixRule", int.class, Object.class);
            for (int usage : USAGES) {
                addRule.invoke(ruleBuilder, matchUsage, new AudioAttributes.Builder().setUsage(usage).build());
            }
            ruleBuilderClass.getMethod("voiceCommunicationCaptureAllowed", boolean.class).invoke(ruleBuilder, true);
            final Object rule = ruleBuilderClass.getMethod("build").invoke(ruleBuilder);

            final Class<?> mixClass = Class.forName("android.media.audiopolicy.AudioMix");
            final Class<?> mixBuilderClass = Class.forName("android.media.audiopolicy.AudioMix$Builder");
            final Object mixBuilder = mixBuilderClass.getConstructor(ruleClass).newInstance(rule);
            mixBuilderClass.getMethod("setFormat", AudioFormat.class).invoke(mixBuilder, format);
            mixBuilderClass.getMethod("setRouteFlags", int.class)
                    .invoke(mixBuilder, mixClass.getField("ROUTE_FLAG_LOOP_BACK_RENDER").getInt(null));
            final Object mix = mixBuilderClass.getMethod("build").invoke(mixBuilder);

            final Class<?> policyClass = Class.forName("android.media.audiopolicy.AudioPolicy");
            final Class<?> policyBuilderClass = Class.forName("android.media.audiopolicy.AudioPolicy$Builder");
            final Object policyBuilder = policyBuilderClass.getConstructor(android.content.Context.class)
                    .newInstance(context);
            policyBuilderClass.getMethod("addMix", mixClass).invoke(policyBuilder, mix);
            final Object built = policyBuilderClass.getMethod("build").invoke(policyBuilder);

            final Method register = AudioManager.class.getDeclaredMethod("registerAudioPolicyStatic", policyClass);
            register.setAccessible(true);
            final Integer result = (Integer) register.invoke(null, built);
            if (result == null || result != 0) {
                throw new AudioException(ErrorCode.AUDIO_CAPTURE_FAILED,
                        "the system refused the audio policy for capturing the sound (" + result + ")");
            }
            policy = built;
            final Method sink = policyClass.getMethod("createAudioRecordSink", mixClass);
            final Object record = sink.invoke(built, mix);
            if (!(record instanceof AudioRecord audio)) {
                throw new AudioException(ErrorCode.AUDIO_CAPTURE_FAILED,
                        "the audio policy made no recorder for capturing the sound");
            }
            return audio;
        } catch (InvocationTargetException e) {
            final Throwable cause = e.getCause() != null ? e.getCause() : e;
            if (cause instanceof SecurityException) {
                throw new AudioException(ErrorCode.PERMISSION_DENIED, "the sound cannot be captured by this process",
                        cause);
            }
            throw new AudioException(ErrorCode.AUDIO_CAPTURE_FAILED,
                    "capturing the sound while the phone keeps playing it failed: " + cause, cause);
        } catch (ReflectiveOperationException | RuntimeException e) {
            throw new AudioException(ErrorCode.AUDIO_CAPTURE_FAILED,
                    "capturing the sound while the phone keeps playing it failed: " + e, e);
        }
    }

    void close() {
        if (policy == null) {
            return;
        }
        final Object built = policy;
        policy = null;
        try {
            final Method unregister = AudioManager.class.getDeclaredMethod("unregisterAudioPolicyAsyncStatic",
                    Class.forName("android.media.audiopolicy.AudioPolicy"));
            unregister.setAccessible(true);
            unregister.invoke(null, built);
        } catch (ReflectiveOperationException | RuntimeException e) {
            Log.w("the audio policy of the sound capture cannot be removed: " + e);
        }
    }
}
