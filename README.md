# indLight
Controller for indirect room lighting using 12 V WS2811 LED strips. Based on the ESP8266-2.

Software will be comming soon (with MQTT client).

## Pictures

This is the panelized version which includes a top lid, to be mounted with stand-offs:

![Top side](pcb/indLight5.jpg)


## Christmas tree firmware

`firmware/` turns the board into a Christmas tree light controller for a WS2812 strip on P3:
13 animations that change every few minutes, plus a web interface at http://tree.local (mDNS) or http://tree/ (DHCP hostname,
if your network's DNS picks it up). The name is `HOSTNAME` in `firmware/include/config.h`.

Flashing (hold the board in bootloader mode for the upload):

```
cd firmware
pio run -t upload -t monitor
```

A new board opens the WiFi network **Christmas Tree Setup**: join it with a phone and pick the
network the tree should use (see below).

Control it with curl:

```
curl tree.local/help
curl tree.local/mode/aurora
curl tree.local/color/gold
curl tree.local/brightness/50%
curl tree.local/off
```

Settings like the maximum number of LEDs and the power budget are in `firmware/include/config.h`.

### Day and night

With *Day & Night mode* on (http://tree.local/daynight), the tree runs normally during office hours
(default Mon - Fri, 8:00 - 18:00, US Pacific time) and switches to a dim night mode with only the
calm animations, at half speed, outside of them. Day and night brightness, night speed, office hours
and time zone are set there and saved automatically. The brightness slider on the home page is a
temporary override until the next switch between day and night (with the mode off, it simply sets
the brightness). The time comes from NTP: until the tree got it once (needs WiFi), it stays in day
mode.

### Other LED strips

http://tree.local/led sets the bit timing, color order and number of LEDs at runtime, with a
waveform preview, presets (WS2812B, SK6812, WS2811) and a test pattern. Changes apply right away
and are kept after pressing *Save*. The LED data is sent by the ESP8266's I2S unit via DMA on GPIO3,
so WiFi can't disturb the timing.

### WiFi network

The tree remembers the last network that worked, also across firmware updates. If it can't connect
(new password, different office), it opens its own WiFi network **Christmas Tree Setup**, but only
during the first 5 minutes after power-on. Join it with a phone: a setup page pops up where you pick
the network and enter the password. The animations keep running meanwhile.

After those 5 minutes the tree runs offline (WiFi off, animations only) and quietly retries the saved
network every few minutes. To get the setup network back, power-cycle the tree.

While the tree is still online, the same page is at http://tree.local/wifi, or use curl:

```
curl -d ssid=MyNetwork -d password=secret tree.local/api/wifi/save
```

New credentials are only saved once the tree could connect with them, otherwise it goes back to the
old network.

### Hardware notes

The ESP-02 module has only 512 KB of flash (GD25Q40), so the firmware can't be updated over WiFi:
flashing needs the serial cable, with GPIO0 pulled low (RTS) while pressing reset.

When the board runs from 5 V instead of 12 V, the LM317 can't make its 5 V rail (it only gets
to ~3 V), so the level shifter U3 has to be powered from the 5 V input directly. Otherwise its
output is too weak for 5 V WS2812B strips: every LED turns white.
