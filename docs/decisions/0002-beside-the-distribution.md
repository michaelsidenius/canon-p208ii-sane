# 2. Installed beside the driver of the distribution

**Situation.** Replacing `libsane-canon_dr.so.1` would be undone by the next update, could disturb other
Canon scanners, and would leave a computer in a state that is hard to explain.

**Choice.** A folder of its own, a configuration folder of its own, and `p208-sane-run`, which points one program to them through
`LD_LIBRARY_PATH` and `SANE_CONFIG_DIR`.

**Because** removing it brings back exactly the old state, and any program can use it without being changed.

**Cost.** Programs have to be started with `p208-sane-run`. Programs run by `sudo` or with raised rights ignore
`LD_LIBRARY_PATH`; put `p208-sane-run` after `sudo`. The driver must be built for the release it runs on.
