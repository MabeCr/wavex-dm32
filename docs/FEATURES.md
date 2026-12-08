# WaveX DM-32 features (0.6.1)

[x] works on the radio  [b] built and checked in the simulator, not yet on the radio  [ ] to do


## 1.1.1
- [x] DM-32s with firmware 01.050 (FD6818B radio chip, section B): detected at start-up; squelch closes on an empty channel and the signal meter reads right (checked on a 01.050 radio)
- [b] Cable port: set up only while the line is quiet, divisor from the real clock; Radio check shows bytes heard on the cable and clock / divisor

## 1.1
- [b] Your own zones stored on the radio: up to 128 zones and 4,000 channels (FM, DMR, NXDN, P25, YSF, M17, D-STAR); edit, add, delete and move on the radio; a new zone with # in Zones; the website's editor (CHIRP/CSV import) at wavexradio.com/dm32/zones
- [b] Scan lists: Zones, * makes a list; 4 on any channel adds it (your own channels are linked, so an edit shows in every list; other channels are copied); 6 scans a zone or list; * removes. Stored as flagged zones, so no extra flash
- [b] Vote scan: a scan list marked Vote (0 in its channel list) keeps the radio on the strongest site of a system whose sites all carry the same calls (2 to 16 sites of one mode). Threshold, margin, peeks during a call, transmit on the voted site or a fixed one; VOTE n/m on Home. Not tried on a radio
- [b] Heard lately: while nothing is received, Home's lower card lists the last three callers (DMR, P25, NXDN, dPMR), newest first, each caller and talk group once, with the callsign from the ID database, the TG, and on a vote scan the site (S2). Kept per scan list or channel; our own ID is left out. Replaces the idle "Listening / My ID" line while there is something to show. Not tried on a radio
- [b] Satellites, stage 1: the next four passes of each satellite (rise and set found to under a second, peak to a few seconds; checked against a brute-force search), a sky plot of the pass (north up, east right; the path dim behind the satellite and bright ahead, rise and set marked), a pass list, and Track / Sky / Passes pages (Up/Down or 1 2 3). The time is the GPS time with a counted clock behind it (a GPS time puts it right), and the place is the GPS fix, else a place typed in (the typing screen comes next), else the last fix. Not tried on a radio
- [b] Satellites, Doppler follow: OK on a satellite puts the VFO on its corrected frequencies and the radio then follows them whatever screen is up, until you turn the dial. The receiver is moved by a quick retune that leaves the audio, squelch and tone alone (no break in what you hear), when 500 Hz behind and not more than every 3 s (about 39 retunes in a 650 s ISS pass at 70 cm, never more than 500 Hz off); the uplink is kept right for the next key-up. Not tried on a radio: whether the quick retune is silent here is the thing to listen for
- [b] Satellites, place and time: * on the Satellites list types a place (a grid square on the phone-style keys, or latitude and longitude as digits) and # types a UTC time, for when the GPS has not given them; a GPS fix or time always takes over. The status bar clock now follows the same clock, so it shows a time from a typed time or between GPS times instead of --:--
- [b] Satellites, signal over the pass: a fourth page (4) charts the receiver's level every 2 s while the radio follows the satellite, from half a minute before the rise to half a minute after the set, with the rise and set marked, the peak and when it came; a stretch with no following stays a gap. Not tried on a radio
- [b] Satellites, SO-50 arming: with SO-50 followed, 5 on the Track page sends the arming carrier (74.4 Hz, 2 s) and counts the repeater's ten awake minutes ("Armed, 9:50 left"); contacts then use 67.0 Hz. A satellite's tone is now sent on the uplink only: before, the 67.0 Hz was also set as the receive tone, which would have kept a downlink without it muted. The microphone is open during the carrier (stay quiet): muting it is untested on the hardware. Not tried on a radio
- [b] Satellites, pass alerts: on a satellite's Passes page 5-8 mark that row's pass for a chime and note (Settings > Pass alarm: 5 or 10 minutes before the rise), 9 marks the satellite for every pass (kept over power-off, up to 10; passes under 10 degrees are skipped unless marked themselves). Marked passes show ALERT and are forgotten at power-off. Changed from before: the alarm used to chime for every satellite's every pass; now only for those you mark
- [b] APRS frequency and path (Settings > DMR & digital: APRS on, APRS via): the frequency of N America 144.390, Europe 144.800, Australia 145.175, New Zealand 144.575, Japan 144.660, China 144.640, or the ISS packet digipeater (ISS VHF 145.825, ISS UHF 437.550); and how far digipeaters pass a beacon: None, WIDE1-1, WIDE1-1+WIDE2-1 (the default, as before), WIDE2-1, WIDE2-2, ARISS (the ISS digipeater's alias, for a pass: switch back afterwards). The decoder and the beacons follow it. No Doppler retune on the ISS UHF frequency (about 10 kHz over a pass): retune by hand. Not tried on a radio
- [b] Satellites, element sets on the radio: the Track page says how old the satellite's element set is (orange from 14 days), and the app warns when it opens if the oldest is past 14 days. P1 twice in the list removes a satellite (the website's list, or the built-in one, becomes the radio's own in the same flash sector; removing them all brings the built-in list back). The radio can also take a satellite from an element set (two lines, check digits and catalog number checked, same number and name replaces, ten at most), which is what receiving them by sound uses: there is no keypad entry yet. Alerts keep working for a satellite from the radio's own list. Not tried on a radio
- [b] Satellites, receive element sets by sound: 0 in the list opens Receive sound (FM channels only); play the sender's audio at the microphone (the RadioFoundry frame format, so its sat-tle-tools sender works; names cut to 15 characters, arming fields ignored). It decodes with the APRS demodulator, counts frames heard of the set, and OK / Back / PTT saves in one flash write. A satellite the radio has is updated when the sent epoch is later (every profile of that orbit, so the ISS and its repeater move together); a new one is added while there is room, else the screen says how many were not stored because the list is full. A satellite loaded without frequencies takes the sender's. Tested against the shared byte-exact vectors and a JavaScript AFSK sender; NOT tried with a real phone at the microphone: the level into the demodulator is unknown (the screen shows a level bar)
- [b] Flip screen (Settings > Display, or a side key: Settings > Keys > Flip screen): the picture is turned 180 degrees for a radio worn upside down, and Up and Down swap so they still point the way they look. Not tried on a radio: it assumes the display controller's scan-direction setting 0x00 is the half turn of the case's 0xC0
- [b] Find any channel by name across every zone (Tools, or 1 in a channel list); priority channel (7); scan all zones
- [b] Settings > Keys: SK1 short, and SK1 / SK2 / P1 / P2 held, set to an app or action
- [b] Any repeater offset: +-600k, 1.6M, 3M, 5M, 7.6M, 12M, or a custom one you type; any DMR talk group (Settings > Talkgroup = Custom, or type it in the Call app and press Group)
- [b] GPS track logger with GPX export on the website; NOAA 1050 Hz weather alert watch; sleep timer
- [b] Talker alias send (your call sign); battery saver; watchdog (off by default) and crash log in Radio check
- [b] Freq counter (experimental), VOR ident (Morse ID; the bearing needs audio this radio can't sample), antenna check in the S-meter

## Radio
- [x] Boots, screen, keys (incl. SK1, SK2, PTT), GPS, battery, clock, time zones with daylight saving
- [b] FM receive on both RF sections (A classic, B newer); squelch, signal meter, air band AM
- [b] FM transmit with your radio's factory calibration (page at 0xA7000): Low ~1 W, Mid ~5 W, High full; ramps; no PA unless the PLL locks
- [b] CTCSS (51 tones) and DCS (104 codes, N/I) both ways; offsets; 1750 Hz burst (SK1 while transmitting); roger beep; DCS tail; TX limit; busy lock
- [b] Broadcast FM (SK2), NOAA weather, scan, dual watch, band scope
- [b] DMR Tier II receive and transmit: talkgroups, private calls, caller ID, color code, timeslot, codeplug TX contacts, your DMR ID (voice codec from your own Baofeng file, added by the installer)
- [ ] DMR through a repeater: TX timing aligned to the repeater (receive works; TX uses its own slot timing)
- [ ] NXDN 4800 receive (demodulator and frame decoder written, not yet in the menus), then transmit
- [ ] P25 Phase 1 receive and transmit, then trunking (needs the IMBE voice codec, written from scratch)
- [ ] DTMF, MDC-1200, VOX, DMR texts, hotspot, web channel editor
- P25 Phase 2: not planned (the HR_C7000 can't, and local Phase 2 systems are on 700/800 MHz, outside the DM-32)

## Channels
- [b] Your codeplug's zones and channels; WaveX zone (calling, NOAA, GMRS, MURS, marine, air guard); Memories (Tools > Save VFO); repeaters for your area loaded from wavexradio.com, nearest first from GPS (or your last GPS position)
- [b] Settings saved across power-off (one 4 KB sector at 0xFFF000; nothing else in the data flash is written)

## Apps
- [b] APRS (decode, distances, beacons, callsign), Pager (POCSAG), Satellites (own SGP4, passes, Doppler tuning), Recent, Contacts, Tools (key test, radio check, save VFO)

## Compared with stock DM32_NRF_049 (FD6818)
- Receive set-up on section A matches stock, including the 0x09 table
- 0x07 "no tone" now 0x046F as stock
- Stock's 53/4B/27/29 sets, its transmit gain set (0x300E6E4 with 1), the tone blocks at 0x300EA48 / 0x300EFD0 (3B/3C/3D/41, 70/72/58-5C) and the 0x43 values 205C/2028 are not called anywhere in that build (checked: direct calls at every halfword, calls from its RAM code, and their addresses as data). Stock only uses 0x43 = 4048 and 3028, as WaveX does. On this radio transmitted tones come from the HR_C7000, not the FD6818
- Section B values can't come from the NRF file (it's the classic-section build); WaveX keeps the set-up known to work on B
- HR_C7000 FM transmit and mic: comparison with stock still open (stock writes the modem through helper functions; being traced)
