# syntax=docker/dockerfile:1

# ==============================================================================
# Stage 1: Builder (Compile C++23 library, examples, run tests, and package SDK)
# ==============================================================================
FROM ubuntu:24.04 AS builder

ARG DEBIAN_FRONTEND=noninteractive
ARG RUN_TESTS=ON

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    ninja-build \
    libgtest-dev \
    ca-certificates \
  && rm -rf /var/lib/apt/lists/*

WORKDIR /workspace
COPY CMakeLists.txt LICENSE README.md ./
COPY cmake ./cmake
COPY include ./include
COPY src ./src
COPY example ./example
COPY test ./test

RUN cmake -S . -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DPRISM_MW_BUILD_EXAMPLES=ON \
    -DPRISM_MW_BUILD_TESTS=${RUN_TESTS} \
    -DPRISM_MW_FETCH_GTEST=ON \
    -DPRISM_MW_INSTALL=ON \
    -DPRISM_MW_INSTALL_EXAMPLES=ON \
  && cmake --build build --parallel

RUN if [ "${RUN_TESTS}" = "ON" ]; then \
      ctest --test-dir build --output-on-failure; \
    fi

RUN cmake --install build --prefix /opt/prism-mw \
  && mkdir -p /dist \
  && cpack --config build/CPackConfig.cmake -C Release -G TGZ -B /dist \
  && rm -rf /dist/_CPack_Packages

# Verify decoupled downstream consumption against installed SDK inside builder
RUN cmake -S example -B /tmp/verify-consumer -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH=/opt/prism-mw \
  && cmake --build /tmp/verify-consumer --parallel \
  && rm -rf /tmp/verify-consumer

# ==============================================================================
# Stage 2: Export (Extract Linux prebuilt SDK .tar.gz to host filesystem)
# Usage: docker build --target export --output type=local,dest=./dist .
# ==============================================================================
FROM scratch AS export
COPY --from=builder /dist/*.tar.gz /

# ==============================================================================
# Stage 3: SDK (C++23 development base image with prism-mw pre-installed)
# Usage: docker build --target sdk -t prism-mw:sdk .
# ==============================================================================
FROM ubuntu:24.04 AS sdk

ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    ninja-build \
  && rm -rf /var/lib/apt/lists/*

COPY --from=builder /opt/prism-mw/ /usr/local/

WORKDIR /app

# ==============================================================================
# Stage 4: Runtime (Minimal container with runnable demo binaries)
# Usage: docker build -t prism-mw . && docker run --rm prism-mw
# ==============================================================================
FROM ubuntu:24.04 AS runtime

RUN useradd --create-home --shell /bin/bash prism

COPY --from=builder /opt/prism-mw/bin/ /usr/local/bin/
COPY --from=builder /opt/prism-mw/share/doc/prism-mw/ /usr/local/share/doc/prism-mw/

USER prism
WORKDIR /home/prism

CMD ["prism-mw-static-demo"]
