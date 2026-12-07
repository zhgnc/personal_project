# The sim's build environment: gcc 15, CMake, Ninja, ccache, the pinned third party libraries (built from
# cmake/dependencies into /opt/deps), and the Python packages the plot scripts use
FROM gcc:15.2.0-trixie@sha256:3ae15afe768b06d0c0fe088d822ba5f8045c26630bdacc8d8e7713cf5d8e7289

RUN apt-get update \
 && apt-get install -y --no-install-recommends cmake ninja-build ccache gdb git python3 python3-venv \
 && rm -rf /var/lib/apt/lists/*

COPY docker/requirements.txt /tmp/requirements.txt
RUN python3 -m venv /opt/venv \
 && /opt/venv/bin/pip install --no-cache-dir -r /tmp/requirements.txt \
 && rm /tmp/requirements.txt
ENV PATH=/opt/venv/bin:$PATH

# The same build a native machine runs on its first configure. The sim's CMake finds the
# libraries here through SIM_DEPS_PREFIX, so it never builds them inside the container
COPY cmake/dependency_versions.cmake /tmp/deps/cmake/dependency_versions.cmake
COPY cmake/dependencies              /tmp/deps/cmake/dependencies
RUN cmake -G Ninja -S /tmp/deps/cmake/dependencies -B /tmp/deps/build -DCMAKE_INSTALL_PREFIX=/opt/deps \
 && cmake --build /tmp/deps/build \
 && rm -rf /tmp/deps
ENV SIM_DEPS_PREFIX=/opt/deps
