#!/usr/bin/env bash

emcmake cmake -S . -B build-web
cmake --build build-web
python3 -m http.server 8000 --directory build-web
