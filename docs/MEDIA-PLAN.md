# Media plan — video and audio encode/decode

**Status: proposal for review. Nothing here is implemented.**

Scope: hardware/software video encode/decode and audio encode/decode/playback
on the MT6797 Redmi Note 4, under the existing GKI/GSI constraints.

## 1. What already works (no vendor code)

The GSI ships the standard **software Codec2 stack**:

- `com.android.media.swcodec` APEX is present (12.9 MB) with the AOSP
  `c2.android.*` decoders/encoders — AVC/H.264, HEVC, VP8, VP9, AV1 decode,
  AVC/HEVC/VP8 encode, plus the audio formats (AAC, MP3, FLAC, Opus, Vorbis,
  AMR, …).
- Codec2 client/registry libraries (`libcodec2`, `libcodec2_client`,
  `libcodec2_hal_common`) and `mediaserver32/64`, `audioserver` are in the
  GSI.

So **format encode/decode does not need a driver or a vendor blob**. It needs
CPU time and, for playback/capture, an audio HAL. Verification:

```sh
service list | grep -E 'media.codec|media.extractor'
dumpsys media.codec            # codec list, once system_server is up
# or a tiny MediaCodec harness through app_process for headless decode
```

This should be checked on the next Android boot before any media work.

## 2. Video

| Path | Feasibility |
|---|---|
| **Software decode/encode** (Codec2 `c2.android.*`) | **Available now** |
| **Hardware codecs** (MTK VCODEC + OMX) | **Out of scope** |

Why hardware video is out of scope:

- The stock implementation is Android 6 OMX (`libMtkOmxVdecEx`,
  `libMtkOmxVenc`, `libstagefright_omx`) with a 3.18 kernel driver
  (`drivers/media/platform/mediatek/mtk_vcodec_*`).
- GKI 6.6's VCODEC driver supports MT8173/8183/8186/8188/8192/8195, **not
  MT6797**; the vendor 3.18 driver would have to be ported and an MTK
  Codec2/OMX component written against Android 15.
- The stock OMX libraries are Android 6 ABI; the framework in 15 no longer
  consumes vendor OMX components in a compatible way.

Decision proposed: keep software video; do not plan a hardware codec port.

## 3. Audio

Audio has two layers; only the second is missing.

### 3.1 Format codecs

Software Codec2 audio components (AAC/MP3/FLAC/Opus/Vorbis/AMR) are part of
the GSI. No work.

### 3.2 Playback / capture (the real gap)

**Kernel — promising:** GKI 6.6 contains mainline MT6797 audio support:

- `sound/soc/mediatek/mt6797/` — AFE PCM, DAI (ADDA, PCM, hostless),
  clocks, and the machine driver;
- `sound/soc/codecs/mt6351.c` — the PMIC codec;
- Kconfig symbols `SND_SOC_MT6797`, `SND_SOC_MT6797_MT6351`, `SND_SOC_MT6351`;
- bindings `Documentation/devicetree/bindings/sound/mt6797-afe-pcm.txt` and
  `mt6797-mt6351.txt`.

Work required:

1. DT nodes (the current `audio@11220000` node uses the vendor compatible
   `mediatek,audio` and has no card/codec):
   - AFE: `compatible = "mediatek,mt6797-audio"`, reg `0x11220000`,
     interrupt 151, the 8 clocks from the binding;
   - codec: `mt6351-sound` node under the pwrap (regmap parent), with the
     codec supplies;
   - card: `compatible = "mediatek,mt6797-mt6351-sound"`, phandles to both.
2. Power/clock plumbing: the binding wants the MT6797 AUDIO power domain,
   but GKI has no MT6797 `scpsys`; add a small power-domain/clock module
   (same approach as `nikel_vproc`) or confirm the domain stays on.
3. Enable the three Kconfig options and load the modules from the ramdisk.
4. Verify headless with ALSA/tinyalsa (`/dev/snd`, `tinymix`/`tinyplay`
   helpers built for `/vendor`).

**Userspace — the main work:** Android 15 audio is an AIDL HAL
(`android.hardware.audio.core`, V3) with `libaudiohal@aidl`; the GSI also
carries HIDL 6/7 clients. The stock `audio.primary.mt6797.so` is the legacy
Android 6 C HAL and is **not loadable** by the 15 audioserver.

Work required:

- a small AIDL audio HAL (NDK build) that configures the ALSA/ASoC card:
  speaker, earpiece, headset, mic, and the usual routes;
- audio policy configuration for the GSI;
- integration test: `dumpsys media.audio_flinger`, `dumpsys audio`, playback
  and capture.

Effort: **medium** (kernel DT/shim is small; the HAL is the bulk).

## 4. Proposed order

1. Verify software video and audio codecs on Android (no code change).
2. Audio kernel: DT nodes, power/clock shim, config; verify ALSA headless.
3. Audio AIDL HAL + policy; verify playback/capture.
4. Hardware video: not planned (document the decision).

## 5. Risks / open questions

- Audio power domain and clock tree without MT6797 `scpsys`.
- PMIC codec enable/mic bias sequencing and board routing (speaker/headset).
- HAL build needs the NDK; audio HAL must match Android 15's AIDL version.
- Headless verification of playback needs a tinyalsa tool; decode tests need
  a small MediaCodec harness (no UI required).
- SELinux stays permissive.
