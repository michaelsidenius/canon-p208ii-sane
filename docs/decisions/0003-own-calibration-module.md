# 3. Our own calibration module, written from scratch

**Situation.** SANE report 911 contains a working proof of concept. It carries no licence statement, searches from the
end of the range (65 calibration scans) and is woven into `canon_dr.c`.

**Choice.** A new module without any knowledge of USB or SANE. It gets a function that measures, and returns the values.
Its numbers come from the report's published findings and from our own measurements. No code, table or value from
Canon's software is in it.

**Because** the licence is clear, the module can be tested against a simulated sensor, thousands of cases a second, and
the patch in `canon_dr.c` stays small.

**Cost.** Improvements to the proof of concept do not arrive here by themselves.
