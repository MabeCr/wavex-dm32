# Vote scan: on-air test plan

Vote scan is built and tested in the web emulator and on the host (`make test`). **Nothing in it has run on a radio.**
This plan is what to do first on a DM-32, in the order that finds the expensive problems early. The emulator cannot
answer the questions in section 0: they are about the receiver and the P25 decoder.

## 0. What is unproven

| # | Question | Why it matters | Where it comes from |
|---|---|---|---|
| R1 | Does `rf_quick_tune` while a digital decoder is running leave the receiver and decoder working afterwards? | A look at another site (`VA_SAMPLE`) retunes the PLL for 60-100 ms and goes back, with no `tune()` and no decoder reset. If the radio comes back mistuned or the decoder never recovers, every look ends the call. | `vote_do` in `src/radio.c` |
| R2 | How many frames does one look cost, and how fast does P25 recover? | A look is 60 ms (peek) or 100 ms (round): one to two P25 voice frames (180 ms each), more if the decoder has to re-find sync. | `PEEK_MS`, `SAMPLE_MS` in `src/vote.c` |
| R3 | Does `rf.dbm` / `rf_level()` read the same on every site? | The vote compares readings of different frequencies. A bias of a few dB between VHF frequencies, or between the sweep's FM tune and the digital tune, decides the wrong site. | `rf_level()`, `rf.dbm` |
| R4 | Does the sweep's quick FM look (`scan_peek`) show a carrier for a P25 / DMR signal? | A digital signal on a noise squelch is a different thing from an FM one; the existing scan relies on it, so this probably works, but vote scan then waits for the member's own sync (700 ms). | `V_SWEEP`, `V_WAIT` |
| R5 | Is "a call" for P25 right? | It is any valid P25 sync (`p25.active`). WaveX channels carry no network code to match. A system on another code, on a site's frequency, would count. | `member_call` |
| R6 | Do the timings suit a real system? | `DWELL` 150 ms, `PROBE` 700 ms, `PEEK_GAP` 2 s, `HANG` 1 s, `RECHECK` 30 s are chosen from RadioFoundry's design, not measured here. | `src/vote.c` |

## 1. What you need

- The WaveX build from `claude/vote-scan`, installed with the usual backup first (the installer never touches update mode).
- **The radio under test**, with a DMR ID set (Contacts).
- **Two transmitters** on two frequencies, to be the two sites, each able to send **P25** (a second and third DM-32 running WaveX: the P25 app sets NAC and talkgroup, and PTT sends). For FM only, any two FM radios.
- **Attenuation** so you can set each site's level: a step attenuator, or distance. Dummy loads with a few feet of coax and a small antenna on the receiver, transmitters on **low power**.
- A **licence** for the frequencies and modes used (amateur or GMRS). Use a clear simplex frequency pair, for example two frequencies in the 2 m band that are quiet where you are, and give your call sign as the rules require.
- Optional: a third radio or an SDR to see where the radio under test actually transmits (section 7).
- Paper or a phone for the record sheet at the end.

Keep the transmitters a few metres apart and the receiver across the room, so that each site's level can be varied by shielding or by moving the antenna, without changing the frequencies.

## 2. Set up (once)

1. On the radio under test, make a zone with the two site channels (Zones, `#`; `5` adds a channel: same mode, here P25 with the same TG; start in **FM** for section 3).
2. Make a scan list (Zones, `*`), add both channels to it (`4` on each).
3. In the list (`0`), set Vote **On**. Leave Threshold -90, Margin 6, Peek **On**, Transmit **Voted site**.
4. Check what was saved: the options screen shows the values after Back and reopen; power-cycle the radio and check again.

**Pass:** the list, its channels and its options survive a power cycle; Vote refuses a list of one channel ("Vote needs 2 to 16 sites") and a list with FM and P25 together ("Vote: one mode only").

## 3. FM first: the vote, without a decoder

FM is the simplest case (a call is the squelch opening), so a failure here is the sweep and the vote, not the decoder.

| Step | Do | Expect |
|---|---|---|
| 3.1 | Start the list (`6` in the list, or `#` on Home with the list's zone selected) | pill reads `VOTE 1/2` (or a site number); the radio cycles the sites when quiet |
| 3.2 | Key site A alone | within about a second the radio is on A, pill shows A's number, audio is clean |
| 3.3 | Key site B alone | the same for B |
| 3.4 | Key both, A about 15 dB stronger than B | A is voted. Reverse it: B is voted. Voting happens at the start of the call; the audio may lose about 100 ms per other site |
| 3.5 | Both keyed, 3 dB apart, then swap which is stronger by 3 dB, several times | **no change of site** (margin 6 dB): the call stays where it was |
| 3.6 | Both keyed, difference 10 dB, then reverse it with the site you are on now weak (under -90 dBm) | with Peek on, the call moves within about 2-4 s |
| 3.7 | Peek **Off**, same as 3.6 | the call stays on the weak site |

**R3:** with both sites at the same real level (same attenuator setting, same transmitter, swapped between the two frequencies), the two sites should read within about 2 dB of each other in the Radio check / S-meter. A larger fixed difference means the readings are biased by frequency, and the vote needs a correction.

## 4. P25: the decoder (R1, R2, R4, R5)

Change both channels to P25 with the same NAC and TG, and put both transmitters on a long P25 call (hold PTT, or send a test voice file).

| Step | Do | Expect |
|---|---|---|
| 4.1 | Vote off. Listen to one site for 60 s in the P25 app. Note **Frames, errors, LC** | the baseline error rate for this level |
| 4.2 | Vote on, a **strong** site and the other off the air, 60 s | the same counts as 4.1: a strong site is never looked away from, so the vote must cost **nothing** |
| 4.3 | Vote on, both sites on the air and close in level, 60 s | one round at the start of the call, then nothing. Compare errors with 4.1 |
| 4.4 | Hold the voted site **weak** (under the threshold) with the other strong, 60 s, Peek on | the call moves to the strong site. Count how many looks happened (one every 2 s while weak), and the audio gap each costs |
| 4.5 | Same, but both sites weak (-100 dBm) | no flapping: the radio does not change site more than a few times a minute. Margin is the damper |
| 4.6 | End the call, wait 40 s without a call | the radio sweeps again after 30 s and returns to the voted site (the pill number stays) |

**R1 / R2:** after every look the radio must be on the voted site's frequency and decoding. Signs of trouble: the call goes silent after a look; the P25 app's frame count stops rising; the radio stays on the other site's frequency (the Home frequency differs from the pill's site). Measure the audio gap with a phone recording of the speaker next to a recording of the transmitter: a look should cost one to two voice frames. **If it costs more than about 0.4 s, or the decoder does not recover, stop here** and tell me the symptom: the fix is probably a full `tune()` after each look instead of the quick retune, at the price of a longer gap.

**R4:** in 4.3 the first call must be found while the radio is **sweeping**, not holding. Start the list with both sites quiet, then key one. If a call is not found within a couple of sweeps, the quick FM look is not showing the P25 carrier.

**R5:** key a P25 call on a different NAC at the same frequency as a site. It should not be told apart (it counts as a call). Note it; it does not fail the test.

## 5. Stress and edges

| Step | Do | Expect |
|---|---|---|
| 5.1 | A list of 16 sites (copies of one channel at different names is enough) | starts; a sweep takes about 2.4 s a pass; no crash |
| 5.2 | A list of 17 | Vote refuses ("Vote needs 2 to 16 sites"); a scan of it is a plain scan |
| 5.3 | Delete a channel from the vote list while voting is stopped, start again | the list works with the rest; a list of one does not vote |
| 5.4 | Switch the radio off while voting; on again | it comes up on the voted site's channel, not voting |
| 5.5 | Run it for an hour on a quiet system | no resets: **Radio check** shows no new crash and the watchdog (if on) has not fired. Note the battery drop against plain scan |
| 5.6 | Press a digit on Home while voting | the vote ends (as a scan does) |
| 5.7 | The same list with dual watch on | note what happens; it is untested |

## 6. Transmit

| Step | Do | Expect |
|---|---|---|
| 6.1 | Voting, the radio on site A, press PTT | transmits on **A**'s transmit frequency and settings; the vote ends and the radio stays on A afterwards (`Back` to leave) |
| 6.2 | Set Transmit to a fixed site B, vote onto A, press PTT | transmits on **B**, whatever is voted |
| 6.3 | PTT during a sweep (quiet system) | transmits on the **voted** site, not the one the sweep happens to be on |
| 6.4 | Use a third radio or SDR to confirm each transmit frequency | matches the table above |

Transmit only into a dummy load or on a legal frequency with your call sign. 6.3 matters most: a transmitter that follows the sweep would be a bug.

## 7. What to record

For each run: build and date, frequencies, modes, levels at the receiver (dBm from the S-meter), the settings (threshold, margin, peek), what you saw, and a phone recording where audio matters.

| Run | Section | Setting | Expected | Seen | Pass? |
|---|---|---|---|---|---|

Send me the failures and the P25 counters from 4.1-4.4. The numbers I want most are: the audio gap per look (R2), the dB difference at equal level (R3), and whether the call was found during a sweep (R4).

## 8. If it does not pass

| Symptom | Likely cause | Change |
|---|---|---|
| Call lost after every look | the quick retune does not restore the decoder (R1) | a full `tune()` after a look in `vote_do` (costs a longer gap) |
| Gaps too long | `SAMPLE_MS` 100 / `PEEK_MS` 60 are too long for the settle | shorter looks, or fewer (`PEEK_GAP`) |
| Wrong site voted at equal level | frequency-dependent reading (R3) | a correction table per band, or a larger default margin |
| Calls missed in a sweep | `DWELL` 150 ms is too short for the squelch to open, or the carrier is not seen (R4) | longer dwell; or probe with the member's own decoder |
| Flapping between sites | margin too small for the system's fading | a larger margin (it is a setting) |
| Radio sweeps forever on a quiet system | expected until a first strong call: it does not hold a site it has not heard | none |

All of these are constants at the top of `src/vote.c` or one function in `src/radio.c`.
