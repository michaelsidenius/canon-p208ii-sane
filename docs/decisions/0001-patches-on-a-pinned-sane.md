# 1. Patches on a pinned SANE version

**Situation.** The driver needs a few changes inside SANE's `canon_dr.c`, a file of 9000 lines that is still being developed.

**Choice.** Keep only our changes: small patches and our own files in `src/`, applied to one exact commit named in
`upstream.lock`. No fork, no copy of SANE in this repository.

**Because** it stays visible what is ours, a newer SANE can be adopted by moving one line and repairing what no longer
fits, and each patch can be offered to SANE as it is.

**Cost.** Building needs the network once, and patches have to be refreshed after changes (`scripts/refresh-patches.sh`).
