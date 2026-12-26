# Build environment. Holds no game data; the repository is mounted at /work.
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

ENV TOOLCHAIN=/opt/toolchain PYTHONDONTWRITEBYTECODE=1
WORKDIR /work
