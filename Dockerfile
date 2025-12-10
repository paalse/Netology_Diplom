# Use Ubuntu as the base image
FROM ubuntu:24.04

# Prevent interactive prompts during package installation
ENV DEBIAN_FRONTEND=noninteractive

# Install build dependencies and libraries
# We install cmake, gcc, boost, libpqxx (postgres), openssl, and gumbo
RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    libboost-all-dev \
    libpqxx-dev \
    libssl-dev \
    libgumbo-dev \
    && rm -rf /var/lib/apt/lists/*

# Set working directory inside container
WORKDIR /app

# Copy the entire project into the container
COPY . .

# --- Build Spider ---
WORKDIR /app/Spider
RUN rm -rf build && mkdir build && cd build && \
    cmake .. && \
    make

# --- Build Finder ---
WORKDIR /app/Finder
RUN rm -rf build && mkdir build && cd build && \
    cmake .. && \
    make

# Reset workdir
WORKDIR /app