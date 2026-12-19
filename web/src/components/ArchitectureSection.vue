<script setup>
import { computed } from 'vue';
import {
  AlertTriangle,
  Binary,
  Boxes,
  Cpu,
  Feather,
  FileCode2,
  Gauge,
  Headset,
  Layers3,
  ShieldCheck,
  Smartphone,
  Volume2,
  Wand2,
} from 'lucide-vue-next';

const props = defineProps({
  release: { type: Object, required: true },
});

const stages = [
  {
    num: '01',
    title: 'Inputs & master clock',
    text: 'Rotation vector, gyroscope, accelerometer, linear acceleration, pointer/drag, optional microphone or picked-file audio FFT (level, bass, mid, treble, beat) and a 120 BPM fallback clock. The first real rotation sample calibrates the stage-forward frame.',
    tags: ['~60 Hz JNI', 'sensor fusion', 'mic / file FFT'],
    accent: '#42f5e6',
  },
  {
    num: '02',
    title: 'Modulation layer',
    text: 'Normalised Control Signals A/A1–A3, four MOD sources, Time Dilation 0.01–2×, velocity and reversal, the four Alchemy energy buffers and 12 palettes of five-stop Color Stories. With live audio the microphone or file bands and beat envelope replace the synthesised LFO mix.',
    tags: ['A / A1–A3', 'MOD1–MOD4', 'Heat · Mass · Flow · Light'],
    accent: '#9b7bff',
  },
  {
    num: '03',
    title: 'Simulation & CPU geometry',
    text: 'Effect-specific simulation before any draw call: Gray–Scott 128², Physarum 16,000 × 288×162, a 810-node space-colonisation tree, 4,390 depth-sorted splats, tessellated ribbons and tree lines.',
    tags: ['CPU fields', 'per-view sort', 'instance buffers'],
    accent: '#ffc857',
  },
  {
    num: '04',
    title: 'Vulkan scene pipelines',
    text: 'A 544-byte UBO layout drives specialised pipelines: equirect Zome sky, per-effect stage shaders, instanced masked petals with RD embossing, pattern ribbons, vertex-shader sprites, Gaussian splats, glow lines, the world-space 3D menu plane and live bass/mid/high audio bands.',
    tags: ['Vulkan 1.1', 'HDR16F + D32', 'no compute extension'],
    accent: '#ff5cb8',
  },
  {
    num: '05',
    title: 'Post-process & output',
    text: 'Soft-knee bloom at 1/4 and 1/16 resolution, exposure, five-stop depth grade, procedural LUT, fader and mirror, ACES tonemapping and gamma. Flat/VR render directly; 360° and fulldome capture a six-layer cubemap first.',
    tags: ['4 output modes', '6-face cubemap', 'ACES'],
    accent: '#ff8a4c',
  },
];

const specs = computed(() => [
  { icon: Cpu, value: 'Vulkan 1.1', label: 'raw C++20 renderer', note: '4,236 lines of C++ · no engine' },
  { icon: Layers3, value: 'HDR16F + D32', label: 'offscreen scene target', note: 'RGBA16F colour · 32-bit depth' },
  { icon: Binary, value: '28', label: 'SPIR-V shader binaries', note: 'from 17 GLSL 450 sources' },
  { icon: FileCode2, value: '2,269', label: 'lines of GLSL', note: 'per-effect stage + two post variants' },
  { icon: ShieldCheck, value: '1', label: 'optional permission', note: 'RECORD_AUDIO only for mic/file FFT · no INTERNET' },
  { icon: Smartphone, value: props.release.apk.sizeLabel, label: 'signed release APK', note: 'arm64-v8a + x86_64 · Android 9+' },
  { icon: Boxes, value: '4', label: 'output modes', note: 'flat · stereo VR · 360° · dome' },
  { icon: Gauge, value: 'Adaptive', label: 'internal resolution', note: 'per-effect tiers, software-aware' },
]);

const notes = [
  {
    icon: Headset,
    tag: 'VR scope',
    title: 'Phone-HMD stereo with a world-space 3D menu',
    text: 'VR mode is side-by-side stereo with IPD, 84° per-eye FOV, lens pre-distortion and gyro head tracking — plus a true world-space 3D scene panel rendered by the Vulkan post pass: all 17 thumbnails and live settings sit on a fixed-in-scene texturised quad with stereo parallax, barrel-warped like the world behind it, not head-locked. Turn your head to sweep the panel under the reticle and hold gaze for ~1.1 s to select; RECENTER or automatic re-centring keeps it reachable, and touch ray-picking works in either eye. Built for a phone-in-headset viewer, with no PC-tethered runtime integration.',
    accent: '#ff5cb8',
  },
  {
    icon: Wand2,
    tag: 'G.9 scope',
    title: 'Dreamweave is procedural',
    text: 'The report’s ninth frontier is a style-injected hallucination concept; this implementation is its honest procedural approximation using swirl warps, palette transfer and ornaments. No neural network runs on the device.',
    accent: '#ffc857',
  },
  {
    icon: Volume2,
    tag: 'Audio reactivity',
    title: 'Microphone, picked files or synth clock',
    text: 'Live AudioRecord FFT (bass, mid, treble and beat onset) or MediaPlayer + Visualizer analysis of any picked music file (sampling rate normalised from Visualizer milliHertz, normalized scaling mode) drives A/A1–A3, MOD sources, Alchemy energies and geometry. Every one of the 17 effects also tunes its own parameters from explicit bass, mid and high bands: expansion, spin, twist, flow speed, palette shift, grain density, warp, orbital speed, glow and sparkle. RECORD_AUDIO is requested only when you enable mic or file analysis; audio never leaves the device. Without an audio source the 120 BPM synth clock takes over.',
    accent: '#42f5e6',
  },
  {
    icon: Feather,
    tag: 'Quality scope',
    title: 'Adaptive quality, no benchmark claims',
    text: 'Each effect picks an internal render scale; heavy procedural scenes use fewer pixels and upscale through the full-resolution post pass. SwiftShader software Vulkan is detected and lowers the tier further.',
    accent: '#9b7bff',
  },
];
</script>

<template>
  <section id="architecture" class="section arch">
    <div class="container">
      <div class="section-head" v-reveal>
        <span class="eyebrow">Architecture &amp; implementation</span>
        <h2 class="section-title">Native Vulkan. <em>No engine in the room.</em></h2>
        <p class="section-lead">
          Every frame is assembled by hand: C++ systems, raw Vulkan pipelines and GLSL stage shaders
          compiled once per effect. Java only handles the window, sensors and the glass interface.
        </p>
      </div>

      <div class="arch__grid">
        <!-- Frame graph -->
        <div class="frame glass" v-reveal>
          <div class="frame__head">
            <span class="mono"><Boxes :size="15" /> FRAME GRAPH</span>
            <span class="mono frame__meta">60 Hz · dt × time dilation</span>
          </div>
          <ol class="frame__list">
            <li v-for="stage in stages" :key="stage.num" class="frame-step" :style="{ '--accent': stage.accent }">
              <div class="frame-step__num mono">{{ stage.num }}</div>
              <div class="frame-step__body">
                <h3>{{ stage.title }}</h3>
                <p>{{ stage.text }}</p>
                <div class="frame-step__tags">
                  <span v-for="tag in stage.tags" :key="tag" class="mono">{{ tag }}</span>
                </div>
              </div>
            </li>
          </ol>
        </div>

        <!-- Spec grid -->
        <div class="specs">
          <article v-for="(s, i) in specs" :key="s.label" class="spec glass" v-reveal="i * 45">
            <div class="spec__icon"><component :is="s.icon" :size="17" /></div>
            <span class="spec__value mono">{{ s.value }}</span>
            <span class="spec__label">{{ s.label }}</span>
            <span class="spec__note">{{ s.note }}</span>
          </article>
        </div>
      </div>

      <!-- Field notes -->
      <div class="notes" v-reveal="80">
        <div class="notes__head">
          <span class="eyebrow eyebrow--gold"><AlertTriangle :size="13" /> Field notes</span>
          <h3 class="notes__title">What this is — and what it isn’t.</h3>
          <p class="notes__lead">
            The app is faithful to the report’s mechanisms and straightforward about the places where a
            real-time prototype makes a deliberate approximation.
          </p>
        </div>
        <div class="notes__grid">
          <article v-for="note in notes" :key="note.title" class="note glass" :style="{ '--accent': note.accent }">
            <div class="note__top">
              <span class="note__icon"><component :is="note.icon" :size="16" /></span>
              <span class="note__tag mono">{{ note.tag }}</span>
            </div>
            <h4 class="note__title">{{ note.title }}</h4>
            <p class="note__text">{{ note.text }}</p>
          </article>
        </div>
      </div>
    </div>
  </section>
</template>

<style scoped>
.arch__grid {
  display: grid;
  grid-template-columns: minmax(0, 1.15fr) minmax(0, 0.85fr);
  gap: 22px;
  align-items: start;
}

.frame {
  border-radius: 26px;
  padding: 22px 24px 10px;
  background: linear-gradient(165deg, rgba(18, 23, 52, 0.76), rgba(8, 11, 26, 0.86));
}

.frame__head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  padding-bottom: 16px;
  border-bottom: 1px solid rgba(130, 146, 255, 0.14);
  font-size: 10px;
  font-weight: 600;
  letter-spacing: 0.1em;
  color: var(--cyan);
}

.frame__head > span:first-child {
  display: inline-flex;
  align-items: center;
  gap: 8px;
}

.frame__meta {
  color: var(--faint);
  font-weight: 500;
  letter-spacing: 0.04em;
}

.frame__list {
  position: relative;
}

.frame-step {
  position: relative;
  display: grid;
  grid-template-columns: 42px 1fr;
  gap: 16px;
  padding: 20px 0 18px;
}

.frame-step + .frame-step {
  border-top: 1px solid rgba(130, 146, 255, 0.11);
}

.frame-step__num {
  width: 36px;
  height: 36px;
  display: grid;
  place-items: center;
  border-radius: 11px;
  background: color-mix(in srgb, var(--accent) 11%, transparent);
  border: 1px solid color-mix(in srgb, var(--accent) 32%, transparent);
  color: color-mix(in srgb, var(--accent) 82%, white);
  font-size: 11px;
  font-weight: 700;
}

.frame-step__body h3 {
  font-size: 17px;
  font-weight: 620;
  letter-spacing: -0.02em;
  line-height: 1.25;
}

.frame-step__body p {
  margin-top: 6px;
  color: var(--muted);
  font-size: 13.2px;
  line-height: 1.62;
}

.frame-step__tags {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
  margin-top: 10px;
}

.frame-step__tags span {
  padding: 3px 7px;
  border-radius: 6px;
  background: rgba(255, 255, 255, 0.04);
  border: 1px solid rgba(130, 146, 255, 0.13);
  font-size: 9.5px;
  color: #aab6d9;
  letter-spacing: 0.015em;
}

/* Specs */
.specs {
  display: grid;
  grid-template-columns: repeat(2, minmax(0, 1fr));
  gap: 12px;
}

.spec {
  display: flex;
  flex-direction: column;
  gap: 4px;
  padding: 16px 15px 15px;
  border-radius: 18px;
  background: linear-gradient(160deg, rgba(18, 23, 50, 0.62), rgba(9, 12, 28, 0.72));
  transition: transform 0.3s var(--ease-out), border-color 0.3s;
}

.spec:hover {
  transform: translateY(-3px);
  border-color: rgba(146, 164, 255, 0.36);
}

.spec__icon {
  width: 32px;
  height: 32px;
  display: grid;
  place-items: center;
  border-radius: 10px;
  background: rgba(66, 245, 230, 0.09);
  border: 1px solid rgba(66, 245, 230, 0.22);
  color: var(--cyan);
  margin-bottom: 8px;
}

.spec__value {
  font-size: 19px;
  font-weight: 650;
  letter-spacing: -0.03em;
  color: #f4f6ff;
  line-height: 1.15;
}

.spec__label {
  font-size: 12.5px;
  font-weight: 550;
  color: #d3dbf3;
}

.spec__note {
  font-size: 11px;
  color: var(--faint);
  line-height: 1.45;
}

/* Field notes */
.notes {
  margin-top: 64px;
}

.notes__head {
  max-width: 680px;
  margin-bottom: 24px;
}

.notes__head .eyebrow {
  gap: 8px;
}

.notes__head .eyebrow::before {
  display: none;
}

.notes__title {
  margin-top: 12px;
  font-size: clamp(26px, 3vw, 38px);
  font-weight: 620;
  letter-spacing: -0.032em;
  line-height: 1.08;
}

.notes__lead {
  margin-top: 12px;
  color: var(--muted);
  font-size: 14.5px;
  line-height: 1.65;
}

.notes__grid {
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  gap: 14px;
}

.note {
  padding: 17px 16px 17px;
  border-radius: 18px;
  background: linear-gradient(165deg, rgba(18, 23, 50, 0.6), rgba(8, 11, 26, 0.72));
  border-color: color-mix(in srgb, var(--accent) 18%, rgba(130, 146, 255, 0.12));
}

.note__top {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  margin-bottom: 12px;
}

.note__icon {
  width: 32px;
  height: 32px;
  display: grid;
  place-items: center;
  border-radius: 10px;
  background: color-mix(in srgb, var(--accent) 11%, transparent);
  border: 1px solid color-mix(in srgb, var(--accent) 26%, transparent);
  color: var(--accent);
}

.note__tag {
  font-size: 9px;
  font-weight: 600;
  letter-spacing: 0.09em;
  text-transform: uppercase;
  color: color-mix(in srgb, var(--accent) 75%, var(--muted));
}

.note__title {
  font-size: 15.5px;
  font-weight: 620;
  letter-spacing: -0.018em;
  line-height: 1.25;
}

.note__text {
  margin-top: 7px;
  color: var(--muted);
  font-size: 12.5px;
  line-height: 1.6;
}

@media (max-width: 1080px) {
  .arch__grid {
    grid-template-columns: 1fr;
  }
  .specs {
    grid-template-columns: repeat(4, minmax(0, 1fr));
  }
  .notes__grid {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
}

@media (max-width: 760px) {
  .specs {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
}

@media (max-width: 640px) {
  .frame {
    padding: 16px 16px 6px;
    border-radius: 22px;
  }
  .frame-step {
    grid-template-columns: 36px 1fr;
    gap: 12px;
    padding: 16px 0 14px;
  }
  .frame-step__num {
    width: 32px;
    height: 32px;
  }
  .notes {
    margin-top: 44px;
  }
  .notes__grid {
    grid-template-columns: 1fr;
  }
  .spec {
    padding: 14px 12px;
  }
  .spec__value {
    font-size: 17px;
  }
}
</style>
