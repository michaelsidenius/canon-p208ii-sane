# 5. Low noise and headroom as defaults

**Situation.** The same scan can be made with much gain and little light or the other way round, and the white target can be
placed anywhere below 255. Numbers: [calibration.md](../calibration.md#measurements).

**Choice.** Gain 36 at 300 dpi and 52 at 600, white target at 190.

**Because** much light gives a quarter less noise than gain 55 at no cost in time or sharpness, and 36 rather than 30 leaves room
for a weaker lamp. With the target at 190 the brightest paper we have ends below 255, so nothing is lost
that a program could still use.

**Cost.** Untreated images look slightly gray. Who wants white paper straight from the scanner sets `p208-white 235`.
