package com.gamescrcpy.server;

import static org.junit.jupiter.api.Assertions.assertEquals;

import java.util.List;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Test;

@DisplayName("r11 the phone's WiFi address comes from the network it is on, and every other address follows")
class MainAddressesTest {

    @Test
    void r11TheWiFiAddressIsListedFirstAndTheRestOnceEach() {
        assertEquals("192.168.1.5,10.0.0.7,192.168.1.6",
                Main.orderedAddresses(List.of("192.168.1.5"), List.of("10.0.0.7", "192.168.1.5", "192.168.1.6")));
    }

    @Test
    void r11WithoutAWiFiAddressTheOtherAddressesAreKeptInTheirOrder() {
        assertEquals("10.0.0.7,192.168.1.6",
                Main.orderedAddresses(List.of(), List.of("10.0.0.7", "192.168.1.6")));
    }

    @Test
    void r11APhoneWithNoAddressAtAllGivesAnEmptyList() {
        assertEquals("", Main.orderedAddresses(List.of(), List.of()));
    }
}
