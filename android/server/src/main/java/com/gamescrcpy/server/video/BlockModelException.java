package com.gamescrcpy.server.video;

final class BlockModelException extends EncoderException {

    private static final long serialVersionUID = 1L;

    BlockModelException(String message, Throwable cause) {
        super(Kind.FAILURE, message, cause);
    }
}
