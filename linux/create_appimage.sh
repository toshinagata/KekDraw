#!/usr/bin/bash
docker run --rm --user "$(id -u):$(id -g)" \
  -v "$HOME/Development/wxMyProjects:/workspace" \
  kekdraw-ubuntu22 \
  bash -lc 'cd /workspace/KekDraw &&
    cmake --preset ubuntu22-release &&
    cmake --build --preset build-ubuntu22-release -j "$(nproc)"'
