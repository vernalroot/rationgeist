FROM ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates cmake g++ make pkg-config libgl1-mesa-dev clang-format qt6-base-dev qt6-qpa-plugins \
    fonts-dejavu-core squashfs-tools curl file librsvg2-bin \
    dbus-x11 xvfb xauth openbox xdotool x11-utils \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
ARG BUILD_UID=1000
RUN getent passwd "$BUILD_UID" || useradd -M -u "$BUILD_UID" builder
# Use the embedded runtime for release tests even on hosts with an
# AppImageLauncher binfmt handler. No FUSE mount or privileged container.
RUN apt-get update && apt-get install -y --no-install-recommends qemu-user \
    && rm -rf /var/lib/apt/lists/*
