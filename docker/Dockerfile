FROM ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive
# версії зафіксовано: однакова збірка локально і в CI
RUN apt-get update && apt-get install -y --no-install-recommends \
        make gcc-arm-none-eabi=15:10.3-2021.07-4 binutils-arm-none-eabi \
        libnewlib-arm-none-eabi=3.3.0-1.3 libstdc++-arm-none-eabi-newlib \
        python3 git ca-certificates srecord \
        gcc=4:11.2.0-1ubuntu1 libc6-dev gcovr=5.0-2 sigrok-cli=0.7.2-1 \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /workspace
