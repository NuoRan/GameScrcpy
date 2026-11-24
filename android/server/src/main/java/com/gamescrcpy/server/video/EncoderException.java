package com.gamescrcpy.server.video;

public class EncoderException extends Exception {

    private static final long serialVersionUID = 1L;

    public enum Kind {
        UNSUPPORTED,
        BUSY,
        FAILURE,
        DATA
    }

    private final Kind kind;

    public EncoderException(String message, Throwable cause) {
        this(Kind.FAILURE, message, cause);
    }

    public EncoderException(Kind kind, String message, Throwable cause) {
        super(message, cause);
        this.kind = kind;
    }

    public Kind kind() {
        return kind;
    }

    public String describe() {
        final Throwable cause = getCause();
        return cause == null ? getMessage()
                : getMessage() + ": " + cause.getClass().getSimpleName()
                        + (cause.getMessage() == null ? "" : " " + cause.getMessage());
    }
}
