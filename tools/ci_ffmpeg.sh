#!/usr/bin/env bash
# Installs what the tests need on GitHub's Ubuntu machines: FFmpeg for the movie part, and for the shaders Vulkan, glslc and
# a graphics card in software.
#
#     tools/ci_ffmpeg.sh FOLDER
#
# FOLDER holds the packages of an earlier run, or is empty and gets them. With them no server is asked. Without them there
# are three tries; what a try has fetched stays, and after the first one another server is asked.
set -eu
folder=$1
packages="ffmpeg libavformat-dev libavcodec-dev libswscale-dev glslc libvulkan-dev mesa-vulkan-drivers"
mirrors=${MIRRORS:-/etc/apt/apt-mirrors.txt}
fetched=${FETCHED:-/var/cache/apt/archives}
mkdir -p "$folder"

if ls "$folder"/*.deb > /dev/null 2>&1; then
    # Not with apt-get: that asks its server for some of them, although they are here.
    if sudo dpkg --install "$folder"/*.deb; then
        echo "FFmpeg: from the packages that were kept"
        exit 0
    fi
    echo "FFmpeg: the packages that were kept do not fit this machine any more"
    rm -f "$folder"/*.deb
fi

# --fix-broken below is for what a failed dpkg leaves behind.
sudo apt-get clean
for try in 1 2 3; do
    # A server that is slow, not only one that is silent, counts as failed.
    if sudo timeout 40 apt-get -o Acquire::http::Timeout=15 update &&
        sudo timeout 80 apt-get -o Acquire::http::Timeout=15 install -y --fix-broken --no-install-recommends --download-only $packages; then
        sudo apt-get install -y --fix-broken --no-install-recommends $packages
        cp "$fetched"/*.deb "$folder"/
        echo "FFmpeg: fetched at try $try"
        exit 0
    fi
    echo "FFmpeg: try $try failed"
    if [ -f "$mirrors" ]; then
        sudo sed -i.old '/azure/d' "$mirrors"
    fi
done
exit 1
