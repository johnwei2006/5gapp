FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
    gcc-arm-linux-gnueabi libc6-dev-armel-cross make qemu-user gcc libc6-dev file \
    && rm -r /var/lib/apt/lists/*
WORKDIR /src
