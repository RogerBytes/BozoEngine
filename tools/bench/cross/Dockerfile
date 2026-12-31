# (31/12) The bench's build image: SoulCaliburIII_Recomp's own Windows build (scripts/sc3_build.py with the kit
# its release workflow makes: MSYS2 UCRT64's GCC 16.2, CMake, Ninja, Python) run under Wine, nothing installed on the
# host but Docker. The kit is made here from its pins (make_kit.py), every file checked by its SHA-256: the same
# compiler for everyone. Built by tools/bench/build.py --docker-wine (the context: this folder plus the port's
# scripts/build_kit_packages.json and scripts/make_build_kit.py copied into pins/).
FROM debian:trixie-slim

ENV DEBIAN_FRONTEND=noninteractive \
    WINEPREFIX=/wine \
    WINEDEBUG=-all \
    WINEDLLOVERRIDES=mscoree,mshtml=

RUN dpkg --add-architecture i386 \
 && apt-get update \
 && apt-get install -y --no-install-recommends wine wine64 python3 make zstd xz-utils ca-certificates git \
 && rm -rf /var/lib/apt/lists/*

RUN wineboot -i && wineserver -w

COPY make_kit.py /opt/make_kit.py
COPY pins/ /opt/pins/
RUN python3 /opt/make_kit.py --out /kit --pins /opt/pins && rm -rf /tmp/kit-downloads /tmp/kit-work
