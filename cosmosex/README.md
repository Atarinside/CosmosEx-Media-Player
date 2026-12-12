# ffmpeg pour le CosmosEx / ffmpeg for the CosmosEx

`ffmpeg` : FFmpeg 3.2.2 pour le Raspberry Pi du CosmosEx (Raspbian, ARMv7), le même que celui du script
d'installation officiel du CosmosEx. À copier dans `/usr/local/bin/ffmpeg` (voir `../LISEZMOI.md`, « Côté CosmosEx »).

`ffmpeg`: FFmpeg 3.2.2 for the CosmosEx Raspberry Pi (Raspbian, ARMv7), the same as the one from the official
CosmosEx install script. Copy it to `/usr/local/bin/ffmpeg` (see `../README.md`, "CosmosEx side").

MD5 : `571159956d804f1c7178b9849d8e3ab5`

Licence / License : GNU GPL (FFmpeg compilé avec / built with `--enable-gpl`). Sources : `ffmpeg-3.2.2.tar.bz2`
dans la release du dépôt / in the repository release, ou / or https://ffmpeg.org/releases/ffmpeg-3.2.2.tar.bz2.
Options de compilation / build options :
`--enable-gpl --disable-ffprobe --disable-ffserver --disable-debug --disable-doc --disable-libxcb --disable-xlib`
