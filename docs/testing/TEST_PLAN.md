# WaveX DM-32: test plan for the new features

**Who this is for:** anyone with a DM-32 running this build, including people who have never seen these features. You do not need to know how the firmware works. Follow the steps in order, write down what you see, and mark each step Pass or Fail.

**Why it needs doing:** every feature below was built and checked in a computer simulator, with automatic tests. **None of it has run on a real radio yet.** The simulator cannot tell us how the radio's own parts behave (the microphone, the receiver, the screen), so your results are the first real check.

## How to use this document

- Each test has **Steps** (what to press) and **Expect** (what you should see). If what you see is different, that is a **Fail**: write down what you saw instead. A photo of the screen helps.
- "Press" means a short press. "Hold" means a press of about one second.
- Keys: `0`-`9`, `*`, `#` are the number keys. **OK** and **Back** are the round middle key and the back key. **Up** and **Down** are the arrows. **P1** is the left key and **P2** the right key (the ones that move left and right through the Home tiles). **SK1** is the upper side button under PTT and **SK2** the lower one. **PTT** is the transmit key.
- Menus: Settings are grouped. "Settings > DMR & digital > APRS on" means open **Settings**, open the group named **DMR & digital**, then the row named **APRS on**. Apps (such as **SAT**) are in the app grid on the Home screen.
- Do the tests in order the first time. Some later tests use a setting from an earlier one. Each test says when to put things back.
- Sections marked **needs a second radio** or **needs a phone** cannot be done with the radio alone. Skip them and mark "Skipped" if you do not have the equipment.

### Safety and rules

- Several tests only listen. A few make the radio transmit (marked **TRANSMITS**). Transmit only with the licence the frequency needs (amateur or GMRS), give your call sign as the rules require, and use low power into a dummy load or a clear frequency. If unsure, skip those tests.
- Nothing here changes the radio's update mode, so the original Baofeng firmware can always be put back. If you want extra safety, do the **backup page** at wavexradio.com/dm32/backup first.

## What you need

| For | You need |
|---|---|
| Everything | A DM-32 with this firmware installed, charged, and your DMR ID set. |
| Satellites (sections 5 to 8) | The radio outdoors or at a window with a view of the sky for the live tests; the radio's GPS should have a fix (the Home screen shows a green GPS mark). Indoors you can still do the screen tests. |
| Receive sound (section 9) | A phone or computer that can play audio, and the satellite page at **https://mabecr.github.io/sat-tle-tools/** (Chrome or Edge). |
| Callers and Heard lately (sections 1 and 3) | The DMR ID database loaded onto the radio (the website's **My radio** page does this), and a second radio that can transmit DMR, P25 or NXDN to be heard. |
| Vote scan (section 4) | Two transmitters on two frequencies. The detailed version is in `docs/testing/vote-scan-onair.md`; this document has a short version. |
| APRS (section 10) | Nothing for the screen tests. A second radio or a nearby APRS station helps. |

## Before you start: record the build

| Item | Your answer |
|---|---|
| Your name | |
| Date | |
| Radio (model, and Baofeng firmware it came from, e.g. 01.049) | |
| Firmware build (Settings > About) | |
| Notes about your setup | |

---

## 0. Quick check that the radio is healthy

| # | Steps | Expect | Result |
|---|---|---|---|
| 0.1 | Switch the radio on. | It starts normally and shows the Home screen. | |
| 0.2 | Open **Tools > Radio check**. | A page of readings with no error; note any crash count shown. Write it down: **crashes now = ___** | |
| 0.3 | Look at the clock at the top of the Home screen. | It shows a time (not `--:--`) once the GPS has the time, or after you set one (test 6.3). | |

If 0.1 fails, stop and report it: nothing else is worth testing.

---

## 1. Caller names for P25, NXDN and dPMR (needs a second radio)

**What it is:** when the radio hears a call from someone whose ID is in the ID database, it now shows their callsign and name, not only a number. DMR already did this; P25, NXDN and dPMR are new.

| # | Steps | Expect | Result |
|---|---|---|---|
| 1.1 | Make sure the ID database is loaded (website **My radio** page). On a second radio, set an ID that is in the database, and transmit a short P25 call. Listen on the DM-32 on a P25 channel. | While the call is heard, the DM-32 shows the caller's **callsign and name**, not just the ID number. | |
| 1.2 | Same with NXDN. | Callsign and name shown. | |
| 1.3 | Same with dPMR (if you have a transmitter that can). | Callsign and name shown. | |
| 1.4 | Transmit from an ID **not** in the database. | The ID number is shown on its own, with no wrong name and no blank. | |

---

## 2. Scan lists

**What it is:** a scan list is a special zone of links to channels taken from your other zones. You can scan one list without moving channels around.

| # | Steps | Expect | Result |
|---|---|---|---|
| 2.1 | Open **Zones**. Press `*`. | A new scan list is made and you can name it. Give it a name such as `TESTLIST`. | |
| 2.2 | Go to any channel in another zone and press `4`. Choose your list. Do this for two or three channels. | Each channel is added to the list. | |
| 2.3 | Open the list in **Zones**. | The channels you added are shown. | |
| 2.4 | Edit one channel's name or frequency in its **own** zone. Open the list again. | The change shows in the list too (your own channels are linked, not copied). | |
| 2.5 | In the list, press `6`. | The radio scans just those channels, and stops on a signal. | |
| 2.6 | Stop scanning (Back, or press a digit on Home). | Scanning stops. | |
| 2.7 | Power the radio off and on. Open the list. | The list and its channels are still there. | |
| 2.8 | In the list, select a channel and press `*`. | The channel is removed from the **list** only; it is still in its own zone. | |

---

## 3. Heard lately on the Home screen (needs a second radio)

**What it is:** when nothing is being received, the lower card on Home lists the last three callers heard, newest first, with callsign from the ID database, the talk group, and (in vote scan) the site.

| # | Steps | Expect | Result |
|---|---|---|---|
| 3.1 | Start scanning your list (2.5) or sit on a DMR channel. From a second radio make two or three short DMR or P25 calls using **different IDs**. Wait until the calls end. | Home's lower card shows the callers, newest on top, each with callsign and talk group. | |
| 3.2 | Call again from an ID already listed. | That caller moves to the top; it is **not** listed twice. | |
| 3.3 | Transmit from the DM-32 itself. | Your own ID does **not** appear in the list. | |
| 3.4 | Leave the channel with no signals for a minute. | The card still shows the list, and the old "Listening / My ID" line is back only when the list is empty. | |

---

## 4. Vote scan (needs two transmitters)

**What it is:** a scan list marked **Vote** keeps the radio on the strongest of several sites that all carry the same calls (for example, towers of one system).

This is the biggest feature and the least tested. The full plan is **`docs/testing/vote-scan-onair.md`**. Do this short version first.

**Setup:** make a scan list (test 2.1 to 2.3) of **two** channels on two different frequencies, same mode. Use FM for a first test (any two FM radios can be the two "sites").

| # | Steps | Expect | Result |
|---|---|---|---|
| 4.1 | In the list, press `0`. | An options screen with **Vote**, Threshold, Margin, Peek, Transmit. Set **Vote On**. Leave the others at their defaults. | |
| 4.2 | Back out and reopen the options. Power-cycle the radio and reopen. | The values you set are still there. | |
| 4.3 | Remove all but one channel from the list and try to turn Vote on. | It refuses, with a message about needing 2 to 16 sites. Put the channels back. | |
| 4.4 | Start the list (`6`). | Home shows `VOTE 1/2` (or a site number). The radio steps between the sites while it is quiet. | |
| 4.5 | Transmit briefly on site A's frequency from another radio. | Within about a second the radio is on A and you hear it clearly; the number on screen matches A. | |
| 4.6 | Same for site B. | The same, on B. | |
| 4.7 | **TRANSMITS.** While on a voted site, press PTT briefly (low power, legal frequency). | It transmits on that site, and scanning stops. Note the frequency used. | |

For stronger and weaker signals, P25, and the long list of edge cases, use the detailed vote scan plan.

---

## 5. Satellites: the lists, passes and sky plot

**What it is:** the radio works out when each satellite will pass over you, and shows it. Open the **SAT** app.

> The first time, the radio may need a moment to "search" for passes: you will see `...` beside satellites, then a time and an angle.

| # | Steps | Expect | Result |
|---|---|---|---|
| 5.1 | Open **SAT**. | A list of satellites (the built-in list has 8: ISS, ISS rptr, SO-50, PO-101, AO-91 and others). The bottom line reads `0: sound  *: place  #: time  P1: del`. | |
| 5.2 | Wait a few seconds. | `...` is replaced by the time of the next pass and the highest angle, e.g. `11:39a  12 deg`. | |
| 5.3 | Select the ISS and press OK. | The **Track** page for that satellite, with its details. At the bottom the **Elements** line says how old its orbit data is (see section 8). | |
| 5.4 | Press Down, or `2`. | The **Sky** page: a circle (north is up, east is right) with the satellite's path across the sky, dim behind it and bright ahead. Rise and set are marked. | |
| 5.5 | Press Down, or `3`. | The **Passes** list: the next four passes, each with the time and the highest angle. | |
| 5.6 | Press Down, or `4`. | The **Signal** page (a chart; empty until you follow a satellite, section 7). | |
| 5.7 | Press Back. | You return to the list. | |

**Check the times against something you trust:** open a satellite tracker on your phone (for example, N2YO or Heavens-Above) for the same place, and compare the ISS rise time. They should agree to within about a minute. Write down both times: **radio ___ / phone ___**.

---

## 6. Satellites: place and time

**What it is:** the radio needs to know where and when. It uses the GPS. If the GPS has no fix (for example indoors), you can type a place and a time.

| # | Steps | Expect | Result |
|---|---|---|---|
| 6.1 | In the SAT list press `*`. | A screen to type a place. Type a grid square (for example `FN31`) using the number keys like an old phone (press a key several times for letters), or type latitude and longitude as digits. Press OK. | |
| 6.2 | Look at the list. | A toast says `Place saved`, and the pass times are worked out again for that place. | |
| 6.3 | Press `#`. Type a time as **YYYYMMDDHHMM in UTC** (for example `202612081530`). Press OK. | A toast says `Time set`. The clock at the top of the screen follows it. | |
| 6.4 | Type a nonsense time (for example `999`) and press OK. | A message says `Not a time: YYYYMMDDHHMM`. Nothing changes. | |
| 6.5 | Go outside until the GPS has a fix. | The GPS fix takes over: the place and time you typed are no longer used. | |
| 6.6 | In the place screen press **P1**. | `Typed place forgotten`. | |

---

## 7. Satellites: following the satellite (Doppler), signal chart, SO-50 arming

**What it is:** a satellite's signal changes frequency as it moves (Doppler). Press OK and the radio tunes itself to follow it, without you touching anything. Do this at the time of a **real pass** (use the Passes list; passes over about 20 degrees are best). You only need to **listen**.

| # | Steps | Expect | Result |
|---|---|---|---|
| 7.1 | A few minutes before a pass, open SAT, select **ISS** (or SO-50 or another FM satellite) and press OK. | The radio's frequency changes to the satellite's. The Track page says `Following the Doppler` (green). | |
| 7.2 | Leave the radio and go to Home or another app. | The radio keeps following the satellite on whatever screen is up. | |
| 7.3 | During the pass, listen. Watch the frequency on the radio. | The frequency moves in small steps as the pass goes on. **Listen carefully:** each step should be **silent**: no click, no gap, no drop in the sound you hear. Report any click or interruption. | |
| 7.4 | Turn the dial. | Following stops. | |
| 7.5 | After the pass, open the satellite's **4** page. | A chart of the received signal level over the pass: rise and set marked, the peak and when it came. Times when you were not following show as a gap. | |

**SO-50 arming (needs a radio you can transmit with, TRANSMITS):** SO-50 needs a short "arming" tone before it will repeat you.

| # | Steps | Expect | Result |
|---|---|---|---|
| 7.6 | Follow SO-50 (7.1). On its **Track** page press `5`. | **TRANSMITS** a short tone (about 2 seconds). Stay quiet: the microphone is open. The page then says `Armed, 9:50 left` and counts down. | |
| 7.7 | Press `5` on a satellite that needs no arming. | A message says `This one needs no arming`. | |
| 7.8 | Press `5` before you have followed the satellite. | A message says `OK tunes the radio first`. | |

If you can hear the SO-50 downlink while doing this, note whether the arming worked (the repeater turns on for ten minutes).

---

## 8. Satellites: pass alerts, element age, removing satellites

### 8a. Pass alerts

**What it is:** the radio chimes and shows a note a few minutes before a pass **you have marked**. Only marked passes alert.

| # | Steps | Expect | Result |
|---|---|---|---|
| 8.1 | Open **Settings > Scan & more > Pass alarm**. Set it to 5 minutes (or 10). | The setting is saved. | |
| 8.2 | In SAT, open a satellite's **Passes** page (3). Press `5` (marks the first pass). | The row shows `ALERT`. `6`, `7`, `8` mark the other rows. | |
| 8.3 | Press the same key again. | The mark is removed. | |
| 8.4 | Press `9`. | The satellite is marked for **every** pass. | |
| 8.5 | Press `5` while Pass alarm is off. | A message says `Turn on Settings > Pass alarm`. | |
| 8.6 | Wait for a marked pass to come within your lead time (5 or 10 minutes before it rises). | The radio chimes and shows a note. | |
| 8.7 | Power-cycle the radio. | Marks made with `9` (every pass) are kept; marks on single passes are forgotten. | |

### 8b. Element age

**What it is:** satellite positions come from "element sets" that go out of date. The radio shows how old they are.

| # | Steps | Expect | Result |
|---|---|---|---|
| 8.8 | Open a satellite's **Track** page. Look at the bottom. | An `Elements` line shows the age in days. It turns **orange** from 14 days old. | |
| 8.9 | Open SAT when any satellite's elements are over 14 days old. | A warning appears when the app opens. | |

If all your elements are fresh, you will not see the orange. You can see it by setting the time ahead 3 weeks (test 6.3), then **put the time back right** (let the GPS set it, or retype it).

### 8c. Removing a satellite

| # | Steps | Expect | Result |
|---|---|---|---|
| 8.10 | In the SAT list, select a satellite and press **P1** once. | It **asks** (nothing is removed yet). | |
| 8.11 | Press Down, then P1. | It asks again, on the new satellite (only the same one twice in a row removes it). | |
| 8.12 | Press P1 again on the same satellite. | It is removed and the list closes up. | |
| 8.13 | Remove all of them (take your time). | When there are none left, the built-in list of 8 comes back. | |

---

## 9. Satellites: receive element sets by sound (needs a phone)

**What it is:** a phone plays a sound, the radio listens through its microphone, and the radio stores up-to-date satellite data with no cable. Press `0` in the SAT list.

**This is the least certain feature:** we do not know yet if the microphone hears enough. Please take notes.

**Get the sound:** on your phone or computer open **https://mabecr.github.io/sat-tle-tools/** (Chrome or Edge). Use **Or send by sound**: **Play to the radio**, or **Download the audio (WAV)** to play from any player. Each satellite is sent twice; it takes about 90 seconds for 32.

> Under **Radio firmware** (just above the Play button) choose **WaveX DM-32**. It limits the sound to 10 satellites (what this radio holds) and sends the names the radio uses. Choose the satellites in step 2 first: start with 2 or 3, including **ISS**, **SO-50** or another one the radio already has, so you can see an update, and a new one such as a satellite the radio does not have.
> If the page has no **Radio firmware** choice, it is the old version: choose 10 or fewer satellites yourself, and write that down.

| # | Steps | Expect | Result |
|---|---|---|---|
| 9.1 | Set the radio to an **FM** channel. Open SAT and press `0`. | A **Receive sound** screen: `Play the satellite sound at the microphone`, with a level bar at the bottom. | |
| 9.2 | Set the radio to a **DMR** channel, open SAT and press `0`. | The screen says `Needs an FM channel`. Press Back. Put the radio on FM again. | |
| 9.3 | On the FM channel, press `0`. In a **quiet room**, hold the phone's speaker about 2 cm from the radio's microphone (the small hole on the front, near PTT), volume medium, and play the sound. | The level bar moves while the sound plays. **Note how far it goes:** it should reach well into the green. | |
| 9.4 | Keep playing. | The screen says `Heard 1 of N`, then more. When all are heard it turns green and says `OK to save`. The count shows `New`, `Updated` and `Kept`. | |
| 9.5 | Press OK. | A toast says how many satellites were saved, and you are back in the list. | |
| 9.6 | Open the list and look at the satellites you sent. | They are there, and each one's **Elements** line (Track page) shows a **fresh** age. | |
| 9.7 | Run it again with the **same** sound. | `Kept` rather than `Updated` (nothing newer to take). Press OK: `No new satellites`. | |
| 9.8 | Send one that the radio already has, with newer data (just send a fresh set from the page). | `Updated`. Its element age gets younger. | |
| 9.9 | Fill the list to ten satellites, then send an eleventh. | The screen says `1 not stored: the list is full`. The ten that were there are still there. | |
| 9.10 | Start listening (`0`), then press PTT briefly. **TRANSMITS** (or skip it). | Listening stops and what was heard is saved. | |
| 9.11 | Start listening and press **Back** without playing anything. | You return to the list with no message about satellites. | |

**If 9.3 shows no level or the radio hears nothing:** try a louder volume and a closer speaker, then try a different phone. Write down: phone model, volume, distance, and what the level bar did. This is the most important thing to learn from this section.

**If the level bar moves but nothing is heard:** try slowly (a lower volume or a longer distance); a sound that is too loud can also fail. Write down what worked.

---

## 10. APRS frequency and path

**What it is:** APRS (position and message reports) uses a different frequency in different countries, and a "path" that says how far digipeaters should repeat your beacon. Both can now be chosen.

| # | Steps | Expect | Result |
|---|---|---|---|
| 10.1 | Open **Settings > DMR & digital**. Find **APRS on** and **APRS via**. | Both rows exist. | |
| 10.2 | Choose **APRS on** one at a time and look at the **APRS** app each time: N America (144.390), Europe (144.800), Australia (145.175), New Zealand (144.575), Japan (144.660), China (144.640), ISS VHF (145.825), ISS UHF (437.550). | The APRS app shows and listens on that frequency. | |
| 10.3 | Set **APRS on** to the one for your country. Leave the radio on the APRS app. | If APRS stations are near, they appear in the list. | |
| 10.4 | **APRS via** choices: None, WIDE1-1, WIDE1-1+WIDE2-1, WIDE2-1, WIDE2-2, ARISS. | All are selectable. The default is WIDE1-1+WIDE2-1. | |
| 10.5 | **TRANSMITS.** Send a beacon (APRS app) with the path set to WIDE1-1. Receive it on another radio, or a nearby digipeater; or look in aprs.fi. | The beacon goes out on the chosen frequency and the path is what you set. | |
| 10.6 | Pick **ISS VHF** (145.825) or **ISS UHF** (437.550) and **ARISS** during an ISS pass, then switch back. | The ISS digipeater may answer your beacon. Note: **ISS UHF is not Doppler-corrected**; retune by hand if you try it. Put the settings back after the pass. | |

---

## 11. Flip screen

**What it is:** for a radio worn upside down (for example hanging from a strap), the picture turns 180 degrees, and **Up** and **Down** swap so they still point the way they look.

| # | Steps | Expect | Result |
|---|---|---|---|
| 11.1 | Open **Settings > Display & sound > Flip screen**. Set it **On**. | The whole picture turns upside down. It is fully readable when you turn the radio over. **No broken, shifted or half-blank picture.** | |
| 11.2 | In a list, turn the radio upside down and press the key at the top (now closest to the top of the screen, which is the one printed as Down). | The selection moves **up** the screen, the direction you expect. | |
| 11.3 | Open a few screens: Home, an app, the SAT sky plot, a keypad screen. | All look right, all text readable. | |
| 11.4 | Power-cycle the radio. | It starts flipped (the setting is kept). | |
| 11.5 | Optional: **Settings > Keys**, give SK1 or SK2 (held or short, as the menu offers) the **Flip screen** action. Press that key. | The screen flips each time. | |
| 11.6 | Set **Flip screen** to **Off** (you may need to turn the radio over). | The picture is the right way up again. | |

If the flipped picture is **mirrored** (letters backwards) or shifted, that is a bug: write down what you see. The firmware guesses at the display chip's setting for this, and this is the first time it is tried.

---

## 12. Everything else still works

After testing, make sure the new features did not break the old ones.

| # | Steps | Expect | Result |
|---|---|---|---|
| 12.1 | Receive an FM station or NOAA weather. | Normal sound, squelch closes between signals. | |
| 12.2 | **TRANSMITS.** On a clear FM channel (legal), key up briefly. | Normal transmit; the other radio hears you. | |
| 12.3 | Change a setting, power-cycle. | It is remembered. | |
| 12.4 | Open **Tools > Radio check** again. | The crash count is the same as at test 0.2. If it went up, report it and say what you did last. | |
| 12.5 | Use the radio normally for 30 minutes. | No resets, freezes or strange pictures. | |

---

## Results to send back

Please send:

1. Your completed tables (Pass / Fail / Skipped for each step).
2. For every **Fail**, a sentence on what you saw instead, and a photo if you can.
3. The three numbers I most want:
   - the **audio** during Doppler following: any click or break? (7.3)
   - the **microphone level bar** during sound transfer (9.3), and which phone, volume and distance worked
   - whether **Flip screen** shows correctly or mirrored (11.1)
4. The radio's **Baofeng firmware version** (01.048, 01.049 or 01.050), as the newest one has a different radio chip.

## Summary sheet

| Section | What | Pass | Fail | Skipped |
|---|---|---|---|---|
| 0 | Healthy start | | | |
| 1 | Caller names | | | |
| 2 | Scan lists | | | |
| 3 | Heard lately | | | |
| 4 | Vote scan (short) | | | |
| 5 | Satellite lists, passes, sky | | | |
| 6 | Place and time | | | |
| 7 | Following, signal chart, SO-50 | | | |
| 8 | Alerts, element age, remove | | | |
| 9 | Receive sound | | | |
| 10 | APRS frequency and path | | | |
| 11 | Flip screen | | | |
| 12 | Nothing else broke | | | |
