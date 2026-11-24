package com.gamescrcpy.server.device;

import java.util.List;

public interface Journal {
    List<String> read();

    void write(List<String> lines);

    void clear();
}
