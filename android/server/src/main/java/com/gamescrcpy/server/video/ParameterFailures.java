package com.gamescrcpy.server.video;

import java.util.EnumSet;
import java.util.Set;

final class ParameterFailures {

    enum Parameter {
        BIT_RATE("a bit rate change"), KEY_FRAME("a key frame request"), PAUSE("a pause request"),
        UNREADABLE_FRAME("an unreadable source frame");

        private final String description;

        Parameter(String description) {
            this.description = description;
        }

        String description() {
            return description;
        }
    }

    private final Set<Parameter> reported = EnumSet.noneOf(Parameter.class);

    boolean first(Parameter parameter) {
        return reported.add(parameter);
    }
}
