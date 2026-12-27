VIA_ENABLE = yes
# Deliberate: Remap matrix testing requires live matrix readout.
VIA_INSECURE = yes
OPT_DEFS += -DPRIMEBALL_VIA_SCHEMA=1
SRC += remap_lighting.c primeball_via_guard.c
