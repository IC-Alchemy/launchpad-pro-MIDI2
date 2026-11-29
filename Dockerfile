# Build environment matching the one the README is checked on.
#
#   docker build -t launchpad-pro-midi2 .
#   docker run --rm -v "$PWD":/src launchpad-pro-midi2 make test
#   docker run --rm -v "$PWD":/src launchpad-pro-midi2 make
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      build-essential git ca-certificates \
      gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-arm-none-eabi \
 && rm -rf /var/lib/apt/lists/*

WORKDIR /src
CMD ["make"]
