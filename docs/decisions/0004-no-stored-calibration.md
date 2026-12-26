# 4. Known starting values instead of a stored calibration

**Situation.** The first version needed six seconds before the paper moved. Storing the last result would
have shortened that.

**Choice.** Start the search from values that are typical for the scanner, and measure once per setting. Nothing is stored.

**Because** this alone brought it to 2.5 seconds. A stored result has to belong to one scanner, one resolution and one
mode, goes stale when the lamp warms up or ages, and needs a writable place for every user.

**Cost.** Up to half a second that a stored result might still save.
