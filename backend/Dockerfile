FROM debian:bookworm-slim AS builder

RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ cmake make \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /build

COPY CMakeLists.txt .
COPY include/ include/
COPY src/ src/

RUN cmake -B build -DCMAKE_BUILD_TYPE=Release . \
    && cmake --build build -j$(nproc)

# 运行阶段 - debian:bookworm-slim 支持 ARM64 和 AMD64
FROM debian:bookworm-slim

RUN apt-get update && apt-get install -y --no-install-recommends \
    libstdc++6 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

COPY --from=builder /build/build/classifier /app/classifier
COPY data/ /app/data/

ENV PORT=8080
EXPOSE 8080

CMD ["/app/classifier"]
