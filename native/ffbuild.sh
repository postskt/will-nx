set -e
export PATH=/opt/devkitpro/devkitA64/bin:/ucrt64/bin:$PATH
if [ ! -f ffbuild/config.mak ]; then
bash configure --enable-cross-compile --cross-prefix=aarch64-none-elf- --arch=aarch64 --target-os=none --cpu=cortex-a57 --disable-autodetect --disable-everything --disable-programs --disable-doc --disable-network --disable-pthreads --disable-w32threads --disable-os2threads --disable-avdevice --disable-avfilter --disable-swscale --enable-swresample --disable-avformat --disable-debug --disable-runtime-cpudetect --enable-decoder=mpeg1video,mp2,mp2float --enable-parser=mpegvideo,mpegaudio --enable-neon --extra-cflags="-O3 -fPIC -ffunction-sections -fdata-sections" --extra-ldflags="-specs=nosys.specs" --host-cc=/ucrt64/bin/gcc
fi
make -j6 libavcodec/libavcodec.a libavutil/libavutil.a libswresample/libswresample.a
