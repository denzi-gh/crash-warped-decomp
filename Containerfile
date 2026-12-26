# Build environment. Holds no game data; the repository is mounted at /work.

# GCC 2.8.1 like the release of old-gcc, with two changes that make it write what Sony's own build writes:
# -fwrapv: GCC relies on integers that wrap around. Without it, x + 0x80000000 becomes a subtraction.
# TARGET_FILE_SWITCHING: all data of a file comes before its functions, so strings come before jump tables.
FROM ubuntu:focal@sha256:8feb4d8ca5354def3d8fce243717141ce31e2c428701f6682bd2fafe15388214 AS gcc
RUN apt-get update && apt-get install -y --no-install-recommends bison gcc gcc-multilib make patch
ADD --checksum=sha256:3b30fbfdf93e628373d90d174243f3267b0eec9ebe792bb64fd15b8828c2ea4c \
    https://ftp.gnu.org/gnu/gcc/gcc-2.8.1.tar.gz /gcc.tar.gz
ADD --checksum=sha256:0def8c61fc1fc80068d8952fb085a3c4dbb4069f1f362d70c698969fc3b96cc2 \
    https://github.com/decompals/old-gcc/archive/b74211c9d959e9724802f3177c8229cd67202c87.tar.gz /old-gcc.tar.gz
WORKDIR /gcc
RUN tar xzf /gcc.tar.gz --strip-components=1 \
    && tar xzf /old-gcc.tar.gz --strip-components=1 --wildcards '*/patches' \
    && sed -i 's/include <varargs.h>/include <stdarg.h>/' *.c \
    && patch -p1 obstack.h patches/obstack-2.8.1.h.patch \
    && patch -p1 config/mips/mips.h patches/mips.patch \
    && patch -p1 -i patches/psx.patch \
    && sed -i 's/(TARGET_GP_OPT && ! TARGET_GAS)/TARGET_GP_OPT/' config/mips/mips.h \
    && ./configure --target=mips-sony-psx --host=i386-pc-linux --build=i386-pc-linux \
        --with-endian-little --with-gnu-as \
    && touch insn-config.h \
    && make -j"$(nproc)" cc1 CFLAGS="-std=gnu89 -m32 -static -fwrapv"

FROM python:3.13-slim-trixie@sha256:168d3a5d10f2152f8e8d77b6843ac82c22a846cfefeef7afdf9aa630404e82a7

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        binutils-mipsel-linux-gnu=2.44-3cross1+nmu1+b1 \
        cpp=4:14.2.0-1 \
        ninja-build=1.12.1-1 \
    && rm -rf /var/lib/apt/lists/*

COPY requirements.txt /tmp/
RUN pip install --no-cache-dir --root-user-action=ignore -r /tmp/requirements.txt

COPY toolchain.lock.json tools/fetch_toolchain.py /tmp/
RUN python /tmp/fetch_toolchain.py /tmp/toolchain.lock.json /opt/toolchain
COPY --from=gcc /gcc/cc1 /opt/toolchain/gcc-2.8.1-psx/cc1

ENV TOOLCHAIN=/opt/toolchain PYTHONDONTWRITEBYTECODE=1
WORKDIR /work
