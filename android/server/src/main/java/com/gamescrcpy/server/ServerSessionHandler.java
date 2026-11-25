package com.gamescrcpy.server;

import com.gamescrcpy.protocol.Constants;
import com.gamescrcpy.protocol.Enums.ChannelId;
import com.gamescrcpy.protocol.Enums.ErrorCode;
import com.gamescrcpy.protocol.Enums.KeyAction;
import com.gamescrcpy.protocol.Enums.NoticeLevel;
import com.gamescrcpy.protocol.Enums.NoticeTopic;
import com.gamescrcpy.protocol.Message;
import com.gamescrcpy.protocol.Messages.BackOrScreenOn;
import com.gamescrcpy.protocol.Messages.ConfigureAudio;
import com.gamescrcpy.protocol.Messages.ConfigureVideo;
import com.gamescrcpy.protocol.Messages.DisplayChanged;
import com.gamescrcpy.protocol.Messages.GetClipboard;
import com.gamescrcpy.protocol.Messages.Key;
import com.gamescrcpy.protocol.Messages.Notice;
import com.gamescrcpy.protocol.Messages.ReceiverReport;
import com.gamescrcpy.protocol.Messages.RequestAppIcon;
import com.gamescrcpy.protocol.Messages.RequestAppList;
import com.gamescrcpy.protocol.Messages.RequestFailed;
import com.gamescrcpy.protocol.Messages.RequestKeyFrame;
import com.gamescrcpy.protocol.Messages.RequestScreenshot;
import com.gamescrcpy.protocol.Messages.RequestStorage;
import com.gamescrcpy.protocol.Messages.ResizeDisplay;
import com.gamescrcpy.protocol.Messages.RestartVideo;
import com.gamescrcpy.protocol.Messages.Scroll;
import com.gamescrcpy.protocol.Messages.SetClipboard;
import com.gamescrcpy.protocol.Messages.SetDisplayPower;
import com.gamescrcpy.protocol.Messages.SetOrientation;
import com.gamescrcpy.protocol.Messages.SetMaxFps;
import com.gamescrcpy.protocol.Messages.SetShowTouches;
import com.gamescrcpy.protocol.Messages.SetVideoBitrate;
import com.gamescrcpy.protocol.Messages.SetVideoPaused;
import com.gamescrcpy.protocol.Messages.SetVideoPriority;
import com.gamescrcpy.protocol.Messages.StartApp;
import com.gamescrcpy.protocol.Messages.StartHome;
import com.gamescrcpy.protocol.Messages.SubscribeStatus;
import com.gamescrcpy.protocol.Messages.SystemPanel;
import com.gamescrcpy.protocol.Messages.Text;
import com.gamescrcpy.protocol.Messages.TouchFrame;
import com.gamescrcpy.protocol.Messages.UhidCreate;
import com.gamescrcpy.protocol.Messages.UhidDestroy;
import com.gamescrcpy.protocol.Messages.UhidFeature;
import com.gamescrcpy.protocol.Messages.UhidInput;
import com.gamescrcpy.protocol.Messages.VideoSessionInfo;
import com.gamescrcpy.protocol.Utf8;
import com.gamescrcpy.server.audio.AudioController;
import com.gamescrcpy.server.device.AppService;
import com.gamescrcpy.server.device.BulkRequests;
import com.gamescrcpy.server.device.ClipboardSync;
import com.gamescrcpy.server.device.DeviceStatusSampler;
import com.gamescrcpy.server.device.ForegroundTracker;
import com.gamescrcpy.server.device.MissingParts;
import com.gamescrcpy.server.device.OrientationLock;
import com.gamescrcpy.server.device.ScreenPower;
import com.gamescrcpy.server.device.ScreenStateReporter;
import com.gamescrcpy.server.device.ScreenshotService;
import com.gamescrcpy.server.device.ShowTouches;
import com.gamescrcpy.server.device.StayAwake;
import com.gamescrcpy.server.device.StorageService;
import com.gamescrcpy.server.device.SystemPanels;
import com.gamescrcpy.server.device.DisplaySnapshot;
import com.gamescrcpy.server.input.InjectionReports;
import com.gamescrcpy.server.input.InputController;
import com.gamescrcpy.server.input.InputDispatch;
import com.gamescrcpy.server.input.TextInjector;
import com.gamescrcpy.server.input.TouchGeometry;
import com.gamescrcpy.server.session.ControlWriter;
import com.gamescrcpy.server.session.SessionServer;
import com.gamescrcpy.server.transport.FrameEndpoint;
import com.gamescrcpy.server.transport.MediaEndpoint;
import com.gamescrcpy.server.uhid.DevUhid;
import com.gamescrcpy.server.uhid.UhidManager;
import com.gamescrcpy.server.video.VideoController;
import com.gamescrcpy.server.wrappers.Apps;
import com.gamescrcpy.server.wrappers.BatteryBroadcast;
import com.gamescrcpy.server.wrappers.Clipboard;
import com.gamescrcpy.server.wrappers.DisplayPower;
import com.gamescrcpy.server.wrappers.RotationLock;
import com.gamescrcpy.server.wrappers.DisplayWatcher;
import com.gamescrcpy.server.wrappers.Displays;
import com.gamescrcpy.server.wrappers.ForegroundApps;
import com.gamescrcpy.server.wrappers.InputInjector;
import com.gamescrcpy.server.wrappers.PlatformException;
import com.gamescrcpy.server.wrappers.ProcessEnvironment;
import com.gamescrcpy.server.wrappers.PowerState;
import com.gamescrcpy.server.wrappers.ScreenStateWatcher;
import com.gamescrcpy.server.wrappers.Screenshots;
import com.gamescrcpy.server.wrappers.StatusBar;
import com.gamescrcpy.server.wrappers.SystemSettings;
import com.gamescrcpy.server.wrappers.Volumes;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

final class ServerSessionHandler implements SessionServer.SessionHandler {

    private static final String SHOW_TOUCHES = "show_touches";
    private static final String STAY_ON_WHILE_PLUGGED_IN = "stay_on_while_plugged_in";

    private final VideoController video;
    private final AudioController audio = new AudioController(
            (code, message) -> notice(NoticeLevel.WARNING, NoticeTopic.AUDIO, code, message));
    private final InputDispatch input;
    private final ClipboardSync clipboard;
    private final ScreenPower screen;
    private final ScreenStateReporter screenState;
    private final OrientationLock orientation;
    private final ShowTouches touches;
    private final StayAwake awake;
    private final ForegroundTracker foregroundState = new ForegroundTracker();
    private final ForegroundApps foreground;
    private final AppService apps;
    private final UhidManager uhid;
    private final BulkRequests bulkRequests;
    private final ScreenshotService screenshots;
    private final StorageService storage;
    private final DeviceStatusSampler status;
    private final SystemPanels panels;
    private final Map<Integer, DisplaySnapshot> reported = new HashMap<>();
    private DisplayWatcher watcher;
    private final ControlWriter control = new ControlWriter();
    private final MissingParts missing = new MissingParts(
            (topic, code, message) -> notice(NoticeLevel.WARNING, topic, code, message));
    private final java.util.concurrent.atomic.AtomicBoolean uhidTold =
            new java.util.concurrent.atomic.AtomicBoolean();
    private boolean displayReadFailed;

    ServerSessionHandler(VideoController video, int touchLeadMillis, boolean stayAwake) {
        this.video = video;
        this.bulkRequests = new BulkRequests(control::write);
        Clipboard clipboard = null;
        try {
            clipboard = Clipboard.create();
        } catch (PlatformException e) {
            missing.add(NoticeTopic.PART_CLIPBOARD, ErrorCode.CLIPBOARD_DENIED,
                    "the clipboard cannot be reached, so text beyond the keyboard is typed character by character and "
                            + "the clipboard is not shared", e);
        }
        this.clipboard = clipboard == null ? null : new ClipboardSync(clipboard, new ClipboardPeer());
        InputController created = null;
        String inputProblem = "";
        try {
            final InputInjector injector = InputInjector.create(
                    reason -> notice(NoticeTopic.INJECTION, ErrorCode.INJECTION_DENIED,
                            "input injection is not permitted (INJECT_EVENTS): " + reason),
                    reason -> notice(NoticeLevel.WARNING, NoticeTopic.INJECTION, ErrorCode.UNSUPPORTED_ANDROID, reason));
            final InjectionReports refusals = new InjectionReports(
                    message -> notice(NoticeLevel.WARNING, NoticeTopic.INJECTION, ErrorCode.INJECTION_DENIED, message),
                    android.os.SystemClock::uptimeMillis);
            final TextInjector text = new TextInjector(injector, clipboard,
                    reason -> notice(NoticeTopic.CLIPBOARD, ErrorCode.CLIPBOARD_DENIED, reason),
                    problem -> notice(NoticeLevel.WARNING, NoticeTopic.INJECTION, ErrorCode.INTERNAL_ERROR, problem),
                    refusals);
            created = new InputController(injector, text, this::touchGeometry, PowerState::interactive,
                    touchLeadMillis, refusals);
        } catch (PlatformException e) {
            Log.w("input will not be injected", e);
            inputProblem = "the phone does not take injected input: " + e.getMessage();
        }
        this.input = new InputDispatch(created, inputProblem,
                problem -> notice(NoticeLevel.ERROR, NoticeTopic.INJECTION, ErrorCode.INJECTION_DENIED, problem));
        ScreenPower screenPower = null;
        try {
            screenPower = new ScreenPower(DisplayPower.create());
        } catch (PlatformException e) {
            missing.add(NoticeTopic.PART_SCREEN_POWER, ErrorCode.CHANNEL_UNAVAILABLE,
                    "the screen cannot be turned off from the computer: " + e.getMessage(), e);
        }
        this.screen = screenPower;
        ScreenStateReporter stateReporter = null;
        try {
            stateReporter = new ScreenStateReporter(ScreenStateWatcher.create(),
                    screenPower != null ? screenPower::off : () -> false,
                    screenPower != null ? screenPower::forget : () -> { }, this::send);
            stateReporter.start();
        } catch (PlatformException | RuntimeException e) {
            missing.add(NoticeTopic.PART_SCREEN_STATE, ErrorCode.CHANNEL_UNAVAILABLE,
                    "the phone's screen state cannot be followed: " + e.getMessage(), e);
            if (stateReporter != null) {
                stateReporter.close();
            }
            stateReporter = null;
        }
        this.screenState = stateReporter;
        OrientationLock orientationLock = null;
        try {
            orientationLock = new OrientationLock(RotationLock.create());
        } catch (PlatformException e) {
            missing.add(NoticeTopic.PART_ORIENTATION_LOCK, ErrorCode.CHANNEL_UNAVAILABLE,
                    "the orientation cannot be locked: " + e.getMessage(), e);
        }
        this.orientation = orientationLock;
        SystemSettings systemSettings = null;
        try {
            systemSettings = SystemSettings.create();
        } catch (PlatformException e) {
            missing.add(NoticeTopic.PART_SETTINGS, ErrorCode.PERMISSION_DENIED,
                    "the phone's settings cannot be read or written, so touches "
                            + "cannot be shown and the phone cannot be kept awake: " + e.getMessage(), e);
        }
        ShowTouches showTouches = null;
        if (systemSettings != null) {
            try {
                systemSettings.getSystem(SHOW_TOUCHES);
                showTouches = new ShowTouches(touchSetting(systemSettings));
            } catch (PlatformException e) {
                missing.add(NoticeTopic.PART_SHOW_TOUCHES, ErrorCode.PERMISSION_DENIED,
                        "touches cannot be shown on the phone: " + e.getMessage(), e);
            }
        }
        this.touches = showTouches;
        StayAwake stay = null;
        if (stayAwake && systemSettings != null) {
            try {
                systemSettings.getGlobal(STAY_ON_WHILE_PLUGGED_IN);
                stay = new StayAwake(stayAwakeSetting(systemSettings));
            } catch (PlatformException e) {
                missing.add(NoticeTopic.PART_STAY_AWAKE, ErrorCode.PERMISSION_DENIED,
                        "the phone cannot be kept awake while it is plugged in: "
                                + e.getMessage(), e);
            }
        }
        this.awake = stay;
        ForegroundApps foregroundApps = null;
        try {
            foregroundApps = ForegroundApps.start(this::foregroundChanged, this::foregroundDisplay);
        } catch (PlatformException e) {
            missing.add(NoticeTopic.PART_FOREGROUND_APP, ErrorCode.CHANNEL_UNAVAILABLE,
                    "the foreground app cannot be reported: " + e.getMessage(), e);
        }
        this.foreground = foregroundApps;
        AppService appService = null;
        try {
            appService = new AppService(Apps.create(), video::videoDisplay, this::launchFailed, bulkRequests);
        } catch (PlatformException e) {
            missing.add(NoticeTopic.PART_APPS, ErrorCode.CHANNEL_UNAVAILABLE,
                    "apps cannot be listed or started: " + e.getMessage(), e);
        }
        this.apps = appService;
        this.uhid = UhidManager.available(DevUhid::open) ? UhidManager.onPhone(DevUhid::open, this::send) : null;
        ScreenshotService screenshotService = null;
        try {
            screenshotService = new ScreenshotService(Screenshots.create(video::showsIndependent), bulkRequests);
        } catch (PlatformException e) {
            missing.add(NoticeTopic.PART_SCREENSHOTS, ErrorCode.CHANNEL_UNAVAILABLE,
                    "lossless screenshots cannot be taken: " + e.getMessage(), e);
        }
        this.screenshots = screenshotService;
        StorageService storageService = null;
        try {
            storageService = new StorageService(Volumes.create(), bulkRequests);
        } catch (PlatformException e) {
            Log.w("the storage amounts cannot be read: " + e.getMessage(), e);
        }
        this.storage = storageService;
        final DeviceStatusSampler.Battery batteryReading = batteryBroadcast();
        this.status = new DeviceStatusSampler(batteryReading != null ? batteryReading : () -> null,
                DeviceStatusSampler::readProcStat, this::send);
        SystemPanels.Platform statusBar;
        try {
            statusBar = StatusBar.create();
        } catch (PlatformException e) {
            missing.add(NoticeTopic.PART_SYSTEM_PANEL, ErrorCode.UNSUPPORTED_ANDROID,
                    "the status bar service cannot be reached to open or close the notification shade: "
                            + e.getMessage(), e);
            statusBar = SystemPanels.unavailable(e.getMessage());
        }
        this.panels = new SystemPanels(statusBar, this::panelFailed);
    }

    long capabilities() {
        long capabilities = 0;
        if (clipboard != null) {
            capabilities |= Constants.CAPABILITY_CLIPBOARD;
        }
        capabilities |= input.capabilities();
        if (uhid != null) {
            capabilities |= Constants.CAPABILITY_UHID | Constants.CAPABILITY_UHID_GAMEPAD;
        }
        if (screen != null) {
            capabilities |= Constants.CAPABILITY_DISPLAY_POWER;
        }
        if (screenState != null) {
            capabilities |= Constants.CAPABILITY_SCREEN_STATE;
        }
        if (orientation != null) {
            capabilities |= Constants.CAPABILITY_ROTATION;
        }
        if (foreground != null) {
            capabilities |= Constants.CAPABILITY_FOREGROUND_APP;
        }
        if (touches != null) {
            capabilities |= Constants.CAPABILITY_SHOW_TOUCHES;
        }
        if (apps != null) {
            capabilities |= Constants.CAPABILITY_APPS;
            if (input.available() && video.supportsIndependentDisplays() && InputInjector.canTargetDisplays()) {
                capabilities |= Constants.CAPABILITY_INDEPENDENT_DISPLAY;
            }
        }
        if (screenshots != null) {
            capabilities |= Constants.CAPABILITY_SCREENSHOT;
        }
        if (storage != null) {
            capabilities |= Constants.CAPABILITY_STORAGE;
        }
        capabilities |= Constants.CAPABILITY_DEVICE_STATUS;
        return capabilities;
    }

    @Override
    public void controlConnected(FrameEndpoint newControl) {
        control.attach(newControl);
        video.controlConnected(control);
        input.connected();
        if (clipboard != null) {
            clipboard.controlConnected();
        }
        missing.beginSession();
        missing.report();
        uhidTold.set(false);
        reportPlatformGaps();
        String watchProblem = null;
        String displayProblem = null;
        synchronized (this) {
            reported.clear();
            try {
                for (DisplaySnapshot display : Displays.get().list()) {
                    reported.put(display.displayId(), display);
                }
                displayReadFailed = false;
            } catch (PlatformException e) {
                displayProblem = displayUnreadable(null, e);
            }
            if (watcher == null) {
                try {
                    watcher = DisplayWatcher.start(this::displayChanged);
                } catch (PlatformException e) {
                    watchProblem = "rotation and display changes cannot be followed: " + e.getMessage();
                }
            }
        }
        if (displayProblem != null) {
            notice(NoticeLevel.WARNING, NoticeTopic.PART_DISPLAY, ErrorCode.CHANNEL_UNAVAILABLE, displayProblem);
        }
        if (watchProblem != null) {
            notice(NoticeLevel.WARNING, NoticeTopic.VIDEO, ErrorCode.CHANNEL_UNAVAILABLE, watchProblem);
        }
        if (foreground != null) {
            synchronized (foregroundState) {
                send(foregroundState.message());
            }
        }
        if (screenState != null) {
            screenState.send();
        }
        if (awake != null) {
            try {
                awake.set(true);
            } catch (PlatformException e) {
                notice(NoticeTopic.STAY_AWAKE, ErrorCode.PERMISSION_DENIED,
                        "the phone refused to stay awake: " + e.getMessage());
            }
        }
    }

    @Override
    public void channelOpened(ChannelId channel, MediaEndpoint media) {
        if (channel == ChannelId.VIDEO) {
            video.videoChannelOpened(media);
        } else if (channel == ChannelId.AUDIO) {
            audio.channelOpened(media);
        }
    }

    @Override
    public void bulkOpened(FrameEndpoint bulk) {
        bulkRequests.bulkOpened(bulk);
    }

    @Override
    public void handle(Message message, FrameEndpoint channel) {
        if (message instanceof TouchFrame touch) {
            input.touch(touch);
        } else if (message instanceof Key key) {
            input.key(key);
        } else if (message instanceof Text text) {
            input.text(text);
        } else if (message instanceof Scroll scroll) {
            input.scroll(scroll);
        } else if (message instanceof BackOrScreenOn back) {
            input.backOrScreenOn(back);
        } else if (message instanceof UhidCreate create) {
            if (uhid != null) {
                uhid.create(create);
            } else {
                uhidMissing();
            }
        } else if (message instanceof UhidInput report) {
            if (uhid != null) {
                uhid.input(report);
            } else {
                uhidMissing();
            }
        } else if (message instanceof UhidDestroy destroy) {
            if (uhid != null) {
                uhid.destroy(destroy);
            } else {
                uhidMissing();
            }
        } else if (message instanceof UhidFeature feature) {
            if (uhid != null) {
                uhid.feature(feature);
            } else {
                uhidMissing();
            }
        } else if (message instanceof ConfigureVideo configure) {
            video.configure(configure);
            if (foreground != null) {
                foreground.refresh();
            }
        } else if (message instanceof SetVideoBitrate bitrate) {
            video.setBitrate(bitrate.bitrate);
        } else if (message instanceof SetMaxFps maxFps) {
            video.setMaxFps(maxFps.maxFps);
        } else if (message instanceof RequestKeyFrame) {
            video.requestKeyFrame();
        } else if (message instanceof SetVideoPaused paused) {
            video.setPaused(paused.paused);
        } else if (message instanceof SetVideoPriority priority) {
            video.setPriority(priority.priority);
        } else if (message instanceof RestartVideo restart) {
            video.restartVideo("reason " + restart.reason);
        } else if (message instanceof ResizeDisplay resize) {
            if (!video.showsIndependentDisplay()) {
                notice(NoticeLevel.ERROR, NoticeTopic.VIDEO, ErrorCode.UNEXPECTED_MESSAGE,
                        "the video of this session is not an independent display, so there is nothing of it to resize");
            } else {
                video.resizeIndependent(resize.width, resize.height);
            }
        } else if (message instanceof ConfigureAudio configure) {
            audio.configure(configure.enabled, configure.bitrate, configure.source, configure.dup);
        } else if (message instanceof SetClipboard set) {
            if (clipboard != null) {
                try {
                    clipboard.set(set);
                } catch (RuntimeException e) {
                    notice(NoticeTopic.CLIPBOARD, ErrorCode.CLIPBOARD_DENIED,
                            "the clipboard refused the computer's text: " + e.getMessage());
                }
            }
        } else if (message instanceof GetClipboard get) {
            if (clipboard != null) {
                clipboard.get(get);
            }
        } else if (message instanceof SetDisplayPower power) {
            if (screen != null) {
                try {
                    screen.set(power.on);
                    if (screenState != null) {
                        screenState.changed();
                    }
                } catch (PlatformException e) {
                    notice(NoticeTopic.SCREEN_POWER, ErrorCode.INTERNAL_ERROR, e.getMessage());
                }
            }
        } else if (message instanceof SetOrientation orient) {
            if (orientation != null) {
                try {
                    orientation.set(orient.mode.wireValue());
                } catch (PlatformException e) {
                    notice(NoticeTopic.ORIENTATION, ErrorCode.INTERNAL_ERROR, e.getMessage());
                }
            }
        } else if (message instanceof ReceiverReport report) {
            video.receiverReport(report);
        } else if (message instanceof SetShowTouches show) {
            if (touches != null) {
                try {
                    touches.set(show.on);
                } catch (PlatformException e) {
                    notice(NoticeTopic.SHOW_TOUCHES, ErrorCode.PERMISSION_DENIED,
                            "the phone refused to show touches: " + e.getMessage());
                }
            }
        } else if (message instanceof RequestAppList request) {
            if (apps != null) {
                apps.list(request);
            } else {
                answerUnavailable(request.requestId, "the apps of this phone cannot be listed");
            }
        } else if (message instanceof RequestAppIcon request) {
            if (apps != null) {
                apps.icon(request);
            } else {
                answerUnavailable(request.requestId, "the icons of this phone cannot be read");
            }
        } else if (message instanceof RequestScreenshot request) {
            if (screenshots != null) {
                screenshots.capture(request);
            } else {
                answerUnavailable(request.requestId, "lossless screenshots cannot be taken on this phone");
            }
        } else if (message instanceof RequestStorage request) {
            if (storage != null) {
                storage.read(request);
            } else {
                answerUnavailable(request.requestId, "the storage amounts of this phone cannot be read");
            }
        } else if (message instanceof StartApp start) {
            if (apps != null) {
                apps.start(start);
            }
        } else if (message instanceof StartHome) {
            if (apps != null && video.supportsIndependentDisplays()) {
                apps.home();
            } else {
                notice(NoticeTopic.DESKTOP, ErrorCode.CHANNEL_UNAVAILABLE,
                        "this phone cannot run an independent display");
            }
        } else if (message instanceof SubscribeStatus subscribe) {
            status.subscribe(subscribe.on, subscribe.periodMs);
        } else if (message instanceof SystemPanel panel) {
            panels.handle(panel);
        } else {
            Log.d(message.type().specName() + " is not supported yet");
        }
    }

    @Override
    public void connectionLost() {
        input.releaseAll();
        if (uhid != null) {
            uhid.connectionLost();
        }
        if (touches != null) {
            touches.restore();
        }
        if (awake != null) {
            awake.restore();
        }
        status.stop();
        control.detach();
        video.connectionLost();
        audio.connectionLost();
        if (clipboard != null) {
            clipboard.connectionLost();
        }
        bulkRequests.connectionLost();
    }

    private final class ClipboardPeer implements ClipboardSync.Peer {
        @Override
        public void send(Message message) {
            control.write(message);
        }

        @Override
        public void pressKey(int keycode) {
            final Key key = new Key();
            key.keycode = keycode;
            key.action = KeyAction.DOWN;
            input.key(key);
            key.action = KeyAction.UP;
            input.key(key);
        }

        @Override
        public void refused(String reason) {
            notice(NoticeLevel.WARNING, NoticeTopic.CLIPBOARD, ErrorCode.CLIPBOARD_DENIED, reason);
        }
    }

    private TouchGeometry touchGeometry() {
        final VideoController.Current current = video.current();
        if (current == null) {
            return null;
        }
        final VideoSessionInfo info = current.info();
        return new TouchGeometry(current.number(), (int) info.displayId, info.displayWidth, info.displayHeight,
                info.cropX, info.cropY, info.cropWidth, info.cropHeight);
    }

    private void launchFailed(NoticeTopic topic, ErrorCode code, String message) {
        notice(NoticeLevel.ERROR, topic, code, message);
    }

    private void panelFailed(ErrorCode code, String message) {
        notice(NoticeLevel.ERROR, NoticeTopic.SYSTEM_PANEL, code, message);
    }

    private void uhidMissing() {
        if (uhidTold.compareAndSet(false, true)) {
            notice(NoticeLevel.ERROR, NoticeTopic.INJECTION, ErrorCode.CHANNEL_UNAVAILABLE,
                    "the phone cannot make UHID devices, so the gamepad and the virtual mouse do not work");
        }
    }

    private void answerUnavailable(long requestId, String message) {
        Log.w("bulk request " + requestId + " cannot be run: " + message);
        final RequestFailed failed = new RequestFailed();
        failed.requestId = requestId;
        failed.code = ErrorCode.CHANNEL_UNAVAILABLE;
        failed.message = Utf8.fit(message, Constants.MAX_MESSAGE);
        control.write(failed);
    }

    private void notice(NoticeTopic topic, ErrorCode code, String message) {
        notice(NoticeLevel.ERROR, topic, code, message);
    }

    private void reportPlatformGaps() {
        final List<String> gaps = ProcessEnvironment.missingParts();
        if (gaps.isEmpty()) {
            return;
        }
        notice(NoticeLevel.WARNING, NoticeTopic.NONE, ErrorCode.INTERNAL_ERROR, "this phone's platform layer is "
                + "incomplete; these parts are missing: " + String.join(", ", gaps)
                + ". Whatever needs them will not work on this phone.");
    }

    private void notice(NoticeLevel level, NoticeTopic topic, ErrorCode code, String message) {
        Log.w(message);
        final Notice notice = new Notice();
        notice.level = level;
        notice.code = code;
        notice.topic = topic;
        notice.message = Utf8.fit(message, Constants.MAX_MESSAGE);
        control.write(notice);
    }

    void shutdown() {
        connectionLost();
        restoreDevice();
        synchronized (this) {
            if (watcher != null) {
                watcher.close();
                watcher = null;
            }
        }
        if (screenState != null) {
            screenState.close();
        }
        if (foreground != null) {
            foreground.close();
        }
        if (apps != null) {
            apps.close();
        }
        if (screenshots != null) {
            screenshots.close();
        }
        if (storage != null) {
            storage.close();
        }
        status.close();
        bulkRequests.close();
        video.close();
    }

    private int foregroundDisplay() {
        return video.videoDisplay();
    }

    private void foregroundChanged(String packageName, String activity, boolean game) {
        synchronized (foregroundState) {
            if (foregroundState.update(packageName, activity, game)) {
                send(foregroundState.message());
            }
        }
    }

    private void send(Message message) {
        control.write(message);
    }

    void restoreDevice() {
        if (screen != null) {
            screen.restore();
        }
        if (orientation != null) {
            orientation.restore();
        }
        if (touches != null) {
            touches.restore();
        }
        if (awake != null) {
            awake.restore();
        }
    }

    private DeviceStatusSampler.Battery batteryBroadcast() {
        try {
            return BatteryBroadcast.create();
        } catch (PlatformException e) {
            missing.add(NoticeTopic.PART_BATTERY, ErrorCode.CHANNEL_UNAVAILABLE,
                    "the battery level and temperature cannot be read, so the "
                            + "phone status shows them as unknown: " + e.getMessage(), e);
            return null;
        }
    }

    private static ShowTouches.Store touchSetting(SystemSettings settings) {
        return new ShowTouches.Store() {
            @Override
            public String get() throws PlatformException {
                return settings.getSystem(SHOW_TOUCHES);
            }

            @Override
            public void put(String value) throws PlatformException {
                settings.putSystem(SHOW_TOUCHES, value);
            }
        };
    }

    private static StayAwake.Store stayAwakeSetting(SystemSettings settings) {
        return new StayAwake.Store() {
            @Override
            public String get() throws PlatformException {
                return settings.getGlobal(STAY_ON_WHILE_PLUGGED_IN);
            }

            @Override
            public void put(String value) throws PlatformException {
                settings.putGlobal(STAY_ON_WHILE_PLUGGED_IN, value);
            }
        };
    }

    private void displayChanged(int displayId) {
        final boolean independent = video.showsIndependent(displayId);
        final DisplaySnapshot snapshot;
        try {
            snapshot = independent ? Displays.get().snapshotOfAny(displayId) : Displays.get().snapshot(displayId);
        } catch (PlatformException e) {
            final String problem = displayUnreadable(displayId, e);
            if (problem != null) {
                notice(NoticeLevel.WARNING, NoticeTopic.PART_DISPLAY, ErrorCode.CHANNEL_UNAVAILABLE, problem);
            }
            return;
        }
        if (snapshot == null) {
            return;
        }
        synchronized (this) {
            displayReadFailed = false;
        }
        video.displayChanged(snapshot);
        if (independent) {
            return;
        }
        synchronized (this) {
            if (snapshot.sameReport(reported.get(displayId))) {
                return;
            }
            reported.put(displayId, snapshot);
        }
        final DisplayChanged changed = new DisplayChanged();
        snapshot.fill(changed.display);
        control.write(changed);
    }

    private String displayUnreadable(Integer displayId, PlatformException cause) {
        final boolean first;
        synchronized (this) {
            first = !displayReadFailed;
            displayReadFailed = true;
        }
        final String what = displayId == null ? "the displays cannot be listed"
                : "display " + displayId + " cannot be read";
        if (!first) {
            Log.d(what + " still: " + cause.getMessage());
            return null;
        }
        return what + ", so the picture's size and turn stay as they were: " + cause.getMessage();
    }
}
