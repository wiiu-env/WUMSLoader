FROM ghcr.io/wiiu-env/devkitppc:20260126

COPY --from=ghcr.io/wiiu-env/wiiumodulesystem:20260126 /artifacts $DEVKITPRO

WORKDIR project
