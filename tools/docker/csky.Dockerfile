# SPDX-License-Identifier: GPL-3.0-or-later
# The CI compiler image: the csky-elf GCC 14 that tools/build-csky-gcc14.sh installs (the build context holds csky-elf/).
FROM ubuntu:24.04
LABEL org.opencontainers.image.source="https://github.com/MabeCr/wavex-dm32"
RUN apt-get update \
	&& DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
		make git python3 ca-certificates libgmp10 libmpfr6 libmpc3 libisl23 zlib1g libzstd1 \
	&& rm -rf /var/lib/apt/lists/*
COPY csky-elf /opt/csky-elf
ENV PATH=/opt/csky-elf/bin:$PATH
RUN csky-elf-gcc --version | head -1
