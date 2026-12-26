ARG IMAGE=scratch
FROM ${IMAGE}

RUN --network=none --mount=type=bind,target=/setup python /setup/tools/install_tools.py

ENV PATH=/opt/toolchain/bin:$PATH PYTHONDONTWRITEBYTECODE=1
WORKDIR /work
