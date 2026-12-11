# Build context: repo root.  docker build -f apps/sim/Dockerfile .
FROM ghcr.io/astral-sh/uv:python3.12-bookworm-slim
# Compiler for the C++ core extension (scikit-build-core fetches CMake itself).
RUN apt-get update && apt-get install -y --no-install-recommends g++ && rm -rf /var/lib/apt/lists/*
WORKDIR /src
ENV UV_COMPILE_BYTECODE=1 UV_LINK_MODE=copy PATH=/src/.venv/bin:$PATH
COPY pyproject.toml uv.lock .python-version ./
COPY packages/kestrel packages/kestrel
COPY apps/sim apps/sim
RUN uv sync --frozen --no-dev --no-editable --package kestrel-sim
CMD ["python", "-m", "kestrel_sim"]
