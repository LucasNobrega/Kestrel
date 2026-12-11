# Build context: repo root.  docker build -f apps/pipeline/Dockerfile .
FROM ubuntu:24.04 AS build
RUN apt-get update && apt-get install -y --no-install-recommends g++ make cmake ca-certificates \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY CMakeLists.txt .
COPY packages/kestrel packages/kestrel
COPY apps/pipeline apps/pipeline
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build -j \
    && ctest --test-dir build --output-on-failure

FROM ubuntu:24.04
COPY --from=build /src/build/apps/pipeline/kestrel-pipeline /usr/local/bin/
WORKDIR /srv
# Relative path: Crow's static-file helper rejects absolute paths.
COPY apps/pipeline/web web
EXPOSE 8000
CMD ["kestrel-pipeline", "web"]
