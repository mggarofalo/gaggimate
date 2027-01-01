# The machine a fork release is built on, frozen: the operating system, Python, Node and git that run the build,
# and every Python package it uses. It holds no PlatformIO package, library or npm package; those come from the
# archive tree (scripts/repro/README.md). Always linux/amd64, the platform of the CI runner, because the compilers
# are 2021 binaries for it.
#
# The user, home and working directory are the CI runner's: the build writes absolute paths into the images, so
# only a build at the same paths gives the same bytes.
FROM python:3.11.18-slim-bookworm@sha256:239247b4474bd06f64928957080b8b3f0e6b889288c1d1c9cbe77ad489628254

ARG NODE_VERSION=22.24.0
ARG NODE_SHA256_X64=d97f6cf3dcda8aac8401ffc168b0e6b6debb387a10816752e40e4bc88de33fa2
ARG NODE_SHA256_ARM64=2c80687029b236cb3db838be270e061391b6cee0bf32ac9aa303a3f15c405152

RUN apt-get update \
    && apt-get install -y --no-install-recommends ca-certificates curl git xz-utils zstd \
    && rm -rf /var/lib/apt/lists/*

# The tarball stays in the image so the archive can hold the file that was checked.
RUN case "$(uname -m)" in \
        x86_64) arch=x64 sum="${NODE_SHA256_X64}" ;; \
        aarch64) arch=arm64 sum="${NODE_SHA256_ARM64}" ;; \
        *) echo "no Node checksum for $(uname -m)" >&2; exit 1 ;; \
    esac \
    && file="node-v${NODE_VERSION}-linux-${arch}.tar.xz" \
    && mkdir -p /opt/downloads /opt/node \
    && curl -fsSL -o "/opt/downloads/${file}" "https://nodejs.org/dist/v${NODE_VERSION}/${file}" \
    && echo "${sum}  /opt/downloads/${file}" | sha256sum -c - \
    && tar -xJf "/opt/downloads/${file}" -C /opt/node --strip-components=1
ENV PATH=/opt/node/bin:$PATH

# Wheels only, so nothing is compiled here, and kept for the same reason as the Node tarball.
COPY requirements.txt /opt/downloads/requirements.txt
RUN pip download --no-cache-dir --only-binary :all: -d /opt/downloads/wheels -r /opt/downloads/requirements.txt \
    && pip install --no-cache-dir --no-index --find-links /opt/downloads/wheels -r /opt/downloads/requirements.txt

RUN useradd --create-home --uid 1001 runner \
    && mkdir -p /home/runner/work/gaggimate/gaggimate \
    && chown -R runner:runner /home/runner
USER runner
ENV HOME=/home/runner \
    PLATFORMIO_SETTING_ENABLE_TELEMETRY=no \
    PIP_DISABLE_PIP_VERSION_CHECK=1 \
    npm_config_update_notifier=false
WORKDIR /home/runner/work/gaggimate/gaggimate
