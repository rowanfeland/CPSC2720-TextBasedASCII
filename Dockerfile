# GCC support can be specified at major, minor, or micro version
# (e.g. 8, 8.2 or 8.2.0).
# See https://hub.docker.com/r/library/gcc/ for all supported GCC
# tags from Docker Hub.
# See https://docs.docker.com/samples/library/gcc/ for more on how to use this image
FROM gcc:13.3

# Install gtest library for unit testing, lcov for code coverage, doxygen for documentation, linting tools, and valgrind
RUN apt-get update && apt-get install -y \
    libgtest-dev \
    cmake \
    doxygen \
    cppcheck \
    cpplint \
    valgrind \
    gdb \
    # takes 15+ minutes to install perl, but is required for lcov
    perl \
    libcapture-tiny-perl \
    libdatetime-perl \
    libtimedate-perl \
    # lcov 2.0 is not available in the default Ubuntu repositories, so we need to download and install it manually
    && cd /tmp \
    && wget https://github.com/linux-test-project/lcov/releases/download/v2.0/lcov-2.0.tar.gz \
    && tar -xzf lcov-2.0.tar.gz \
    && cd lcov-2.0 \
    && make install \
    && cd /tmp \
    && rm -rf lcov-2.0 lcov-2.0.tar.gz \
    # gtest is installed as a source package, so we need to build it manually
    && cd /usr/src/gtest \
    && cmake CMakeLists.txt \
    && make \
    && cp lib/*.a /usr/lib \
    && cd ~ \
    && rm -rf /usr/src/gtest


# These commands copy your files into the specified directory in the image
# and set that as the working location
COPY . project
WORKDIR /project
RUN chmod a+rX /project/Makefile /project/Dockerfile /project/CPPLINT.cfg \
    && chmod -R a+rX /project/include \
    && chmod a+rX /project/docs /project/docs/code /project/docs/code/doxyfile
