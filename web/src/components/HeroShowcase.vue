<script setup>
import { computed, onBeforeUnmount, onMounted, ref } from 'vue';
import {
  ArrowDown,
  ArrowLeft,
  ArrowRight,
  Check,
  Copy,
  Cpu,
  Download,
  Fingerprint,
  Mic,
  Smartphone,
  Sparkles,
} from 'lucide-vue-next';
import { heroSlides } from '../data/effects';
import { asset } from '../utils/asset';
import { copyText, shortHash } from '../utils/clipboard';

const props = defineProps({
  release: { type: Object, required: true },
});

const SLIDE_MS = 5600;
const slides = heroSlides;
const current = ref(0);
const paused = ref(false);
const copied = ref(false);
const autoplay = ref(true);
let timer = null;
let reducedMotion = false;

const slide = computed(() => slides[current.value]);
const apkHref = computed(() => props.release.apk.latestUrl);

function restartTimer() {
  if (timer) clearInterval(timer);
  timer = null;
  if (!autoplay.value) return;
  timer = setInterval(() => {
    if (!paused.value && !document.hidden) go(current.value + 1, false);
  }, SLIDE_MS);
}

function go(next, reset = true) {
  const n = slides.length;
  current.value = ((next % n) + n) % n;
  paused.value = false;
  if (reset) restartTimer();
}

function togglePause() {
  paused.value = !paused.value;
}

async function copyHash() {
  const ok = await copyText(props.release.apk.sha256);
  if (ok) {
    copied.value = true;
    setTimeout(() => (copied.value = false), 1800);
  }
}

const stats = [
  { value: '17', label: 'Live effects' },
  { value: '10', label: 'Frontier algorithms' },
  { value: '12', label: 'Color Stories' },
  { value: '4', label: 'Sensor streams' },
  { value: '4', label: 'Output modes' },
  { value: '3', label: 'Audio sources' },
];

onMounted(() => {
  reducedMotion = window.matchMedia?.('(prefers-reduced-motion: reduce)')?.matches ?? false;
  if (reducedMotion) autoplay.value = false;
  restartTimer();
});

onBeforeUnmount(() => {
  if (timer) clearInterval(timer);
});
</script>

<template>
  <section id="top" class="hero">
    <div class="container hero__grid">
      <!-- Copy column -->
      <div class="hero__copy">
        <div class="hero__badges" v-reveal>
          <span class="badge">
            <span class="badge__dot"></span>
            Native Android · Vulkan 1.1
          </span>
          <span class="badge badge--gold">v{{ release.version }} · signed release</span>
        </div>

        <h1 class="hero__title" v-reveal="60">
          A living instrument <span class="gradient-text">of light</span>, in your pocket.
        </h1>

        <p class="hero__lead" v-reveal="120">
          Amazing turns the architecture of the reference rendering report into a sensor- and
          audio-reactive native app: <strong>17 real-time effects</strong>, all ten Creative Frontiers,
          stereo VR with a world-space 3D gaze-driven scene menu, 360° and fulldome output — every effect tuned by
          bass, mid and high frequencies from your microphone or a picked music file, rendered by hand-written Vulkan, not an engine.
        </p>

        <div class="hero__actions" v-reveal="180">
          <a
            class="btn btn-primary btn-lg"
            :href="apkHref"
            :download="release.apk.latestFile"
            target="_blank"
            rel="noopener"
            title="Download amazing-latest.apk from GitHub Releases"
          >
            <Download :size="18" :stroke-width="2.3" />
            Download APK
            <span class="btn__meta">{{ release.apk.sizeLabel }}</span>
          </a>
          <a class="btn btn-ghost btn-lg" href="#effects">
            Explore the effects
            <ArrowDown :size="17" />
          </a>
        </div>

        <div class="hero__meta" v-reveal="230">
          <span><Smartphone :size="15" /> Android 9+</span>
          <span><Cpu :size="15" /> arm64-v8a + x86_64</span>
          <span><Mic :size="15" /> Mic + music reactive</span>
        </div>

        <button class="hero__hash mono" type="button" v-reveal="260" @click="copyHash" :aria-label="copied ? 'Checksum copied' : 'Copy APK SHA-256 checksum'">
          <Fingerprint :size="15" />
          <span class="hero__hash-label">SHA-256</span>
          <span class="hero__hash-value">{{ shortHash(release.apk.sha256, 12, 8) }}</span>
          <Check v-if="copied" :size="14" class="hero__hash-ok" />
          <Copy v-else :size="14" />
          <span class="hero__hash-tip">{{ copied ? 'Copied' : 'Copy' }}</span>
        </button>
      </div>

      <!-- Viewer column -->
      <div
        class="hero__stage"
        v-reveal="140"
        @mouseenter="paused = true"
        @mouseleave="paused = false"
        @focusin="paused = true"
        @focusout="paused = false"
      >
        <div class="float-chip float-chip--one glass">
          <Sparkles :size="14" />
          <span><b>17</b> effects live in one scene graph</span>
        </div>
        <div class="float-chip float-chip--two glass">
          <span class="live-dot"></span>
          <span>gyro · accel · linear · rotation vector</span>
        </div>

        <div class="viewer glass">
          <div class="viewer__screen">
            <Transition name="viewer-fade" mode="out-in">
              <img
                :key="slide.id"
                class="viewer__img"
                :src="asset(slide.image)"
                :alt="`${slide.name} — ${slide.kicker}`"
                width="2400"
                height="1080"
                fetchpriority="high"
              />
            </Transition>
            <div class="viewer__shade"></div>

            <div class="viewer__top">
              <span class="live-pill"><span class="live-dot"></span> IN APP</span>
              <span class="viewer__code mono">{{ slide.code }}</span>
            </div>

            <div class="viewer__caption">
              <span class="viewer__kicker mono">{{ String(slide.id).padStart(2, '0') }} · {{ slide.kicker }}</span>
              <h2 class="viewer__name">{{ slide.name }}</h2>
              <p class="viewer__short">{{ slide.short }}</p>
            </div>

            <button class="viewer__arrow viewer__arrow--prev" type="button" aria-label="Previous effect" @click="go(current - 1)">
              <ArrowLeft :size="19" />
            </button>
            <button class="viewer__arrow viewer__arrow--next" type="button" aria-label="Next effect" @click="go(current + 1)">
              <ArrowRight :size="19" />
            </button>

            <div class="viewer__progress" aria-hidden="true">
              <button
                v-for="(s, i) in slides"
                :key="s.id"
                type="button"
                class="viewer__bar"
                :class="{ 'is-active': i === current, 'is-paused': paused || !autoplay }"
                :aria-label="`Show ${s.name}`"
                :aria-current="i === current ? 'true' : undefined"
                @click="go(i)"
              >
                <span v-if="i === current" :key="`p-${current}`" class="viewer__bar-fill"></span>
              </button>
            </div>
          </div>

          <div class="viewer__thumbs" aria-label="Choose a showcase effect">
            <button
              v-for="(s, i) in slides"
              :key="s.id"
              type="button"
              class="viewer__thumb"
              :class="{ 'is-active': i === current }"
              :aria-label="`Show ${s.name}`"
              :aria-pressed="i === current"
              @click="go(i)"
            >
              <img :src="asset(s.image)" :alt="s.name" width="240" height="108" loading="lazy" />
              <span class="viewer__thumb-name">{{ s.name }}</span>
            </button>
          </div>
        </div>
      </div>
    </div>

    <!-- Stats strip -->
    <div class="container">
      <div class="hero__stats glass" v-reveal="120">
        <div v-for="(stat, i) in stats" :key="stat.label" class="hero-stat">
          <span class="hero-stat__value mono" :style="{ '--i': i }">{{ stat.value }}</span>
          <span class="hero-stat__label">{{ stat.label }}</span>
        </div>
      </div>
    </div>
  </section>
</template>

<style scoped>
.hero {
  position: relative;
  padding: 148px 0 44px;
}

.hero__grid {
  display: grid;
  grid-template-columns: minmax(0, 0.94fr) minmax(0, 1.06fr);
  gap: 56px;
  align-items: center;
}

.hero__badges {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
  margin-bottom: 24px;
}

.badge {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  padding: 7px 12px;
  border-radius: 999px;
  border: 1px solid rgba(66, 245, 230, 0.24);
  background: rgba(66, 245, 230, 0.07);
  font-family: var(--font-mono);
  font-size: 10.5px;
  font-weight: 600;
  letter-spacing: 0.09em;
  text-transform: uppercase;
  color: #b6fff8;
}

.badge--gold {
  border-color: rgba(255, 200, 87, 0.26);
  background: rgba(255, 200, 87, 0.07);
  color: #ffe1a1;
}

.badge__dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: var(--cyan);
  box-shadow: 0 0 10px var(--cyan);
}

.hero__title {
  font-size: clamp(46px, 5.3vw, 82px);
  line-height: 0.98;
  letter-spacing: -0.048em;
  font-weight: 640;
  text-wrap: balance;
}

.hero__title .gradient-text {
  display: inline;
}

.hero__lead {
  margin-top: 24px;
  max-width: 540px;
  color: var(--muted);
  font-size: 17px;
  line-height: 1.64;
}

.hero__lead strong {
  color: var(--text);
  font-weight: 600;
}

.hero__actions {
  display: flex;
  flex-wrap: wrap;
  gap: 12px;
  margin-top: 30px;
}

.btn-lg {
  padding: 15px 24px;
  font-size: 15px;
}

.btn__meta {
  font-family: var(--font-mono);
  font-size: 11px;
  font-weight: 600;
  padding: 3px 8px;
  border-radius: 999px;
  background: rgba(4, 18, 22, 0.13);
  margin-left: 2px;
}

.hero__meta {
  display: flex;
  flex-wrap: wrap;
  gap: 8px 22px;
  margin-top: 22px;
  color: var(--muted);
  font-size: 13px;
}

.hero__meta span {
  display: inline-flex;
  align-items: center;
  gap: 7px;
}

.hero__meta svg {
  color: var(--cyan);
}

.hero__hash {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  margin-top: 20px;
  padding: 8px 12px;
  border-radius: 10px;
  border: 1px solid rgba(130, 146, 255, 0.16);
  background: rgba(10, 13, 30, 0.62);
  color: var(--muted);
  font-size: 11px;
  cursor: pointer;
  transition: border-color 0.2s, background 0.2s, color 0.2s;
  max-width: 100%;
}

.hero__hash:hover {
  border-color: rgba(66, 245, 230, 0.35);
  background: rgba(15, 21, 44, 0.8);
  color: var(--text);
}

.hero__hash svg:first-child {
  color: var(--gold);
}

.hero__hash-label {
  letter-spacing: 0.08em;
  color: var(--faint);
}

.hero__hash-value {
  color: #dce4ff;
  overflow: hidden;
  text-overflow: ellipsis;
}

.hero__hash-ok {
  color: var(--cyan);
}

.hero__hash-tip {
  font-family: var(--font-mono);
  font-size: 10px;
  letter-spacing: 0.04em;
  color: var(--cyan);
  padding-left: 4px;
}

/* ---------- Viewer stage ---------- */
.hero__stage {
  position: relative;
  min-width: 0;
}

.viewer {
  position: relative;
  padding: 10px;
  border-radius: 30px;
  background: linear-gradient(155deg, rgba(22, 28, 62, 0.86), rgba(9, 12, 28, 0.88));
  border: 1px solid rgba(146, 164, 255, 0.24);
  box-shadow:
    0 40px 90px rgba(0, 0, 0, 0.55),
    0 0 0 1px rgba(255, 255, 255, 0.03) inset,
    0 0 90px rgba(92, 70, 220, 0.16);
}

.viewer::before {
  content: '';
  position: absolute;
  inset: -1px;
  border-radius: 31px;
  padding: 1px;
  background: linear-gradient(140deg, rgba(66, 245, 230, 0.55), rgba(155, 123, 255, 0.15) 35%, rgba(255, 92, 184, 0.4) 100%);
  -webkit-mask: linear-gradient(#000 0 0) content-box, linear-gradient(#000 0 0);
  -webkit-mask-composite: xor;
  mask-composite: exclude;
  pointer-events: none;
  opacity: 0.7;
}

.viewer__screen {
  position: relative;
  aspect-ratio: 20 / 9;
  border-radius: 21px;
  overflow: hidden;
  background: #060714;
  isolation: isolate;
}

.viewer__img {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
  object-fit: cover;
}

.viewer__shade {
  position: absolute;
  inset: 0;
  background:
    linear-gradient(180deg, rgba(4, 6, 16, 0.5) 0%, transparent 24%, transparent 52%, rgba(4, 6, 16, 0.9) 100%),
    linear-gradient(90deg, rgba(4, 6, 16, 0.45) 0%, transparent 38%);
  pointer-events: none;
}

.viewer__top {
  position: absolute;
  top: 14px;
  left: 16px;
  right: 16px;
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 10px;
}

.live-pill {
  display: inline-flex;
  align-items: center;
  gap: 7px;
  padding: 5px 10px;
  border-radius: 999px;
  border: 1px solid rgba(66, 245, 230, 0.32);
  background: rgba(5, 12, 22, 0.66);
  backdrop-filter: blur(10px);
  font-family: var(--font-mono);
  font-size: 9.5px;
  font-weight: 700;
  letter-spacing: 0.12em;
  color: #b9fff8;
}

.live-dot {
  display: inline-block;
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: var(--cyan);
  box-shadow: 0 0 10px var(--cyan);
  animation: live-pulse 1.8s ease-in-out infinite;
}

@keyframes live-pulse {
  0%, 100% { opacity: 1; transform: scale(1); }
  50% { opacity: 0.45; transform: scale(0.82); }
}

.viewer__code {
  padding: 5px 10px;
  border-radius: 999px;
  border: 1px solid rgba(255, 255, 255, 0.15);
  background: rgba(5, 8, 20, 0.58);
  backdrop-filter: blur(10px);
  color: #e8edff;
  font-size: 9.5px;
  font-weight: 600;
  letter-spacing: 0.1em;
}

.viewer__caption {
  position: absolute;
  left: 4.5%;
  right: 4.5%;
  bottom: 9%;
  max-width: 78%;
  pointer-events: none;
}

.viewer__kicker {
  display: block;
  font-size: 10px;
  font-weight: 600;
  letter-spacing: 0.14em;
  text-transform: uppercase;
  color: var(--cyan);
  margin-bottom: 5px;
}

.viewer__name {
  font-size: clamp(24px, 2.5vw, 38px);
  line-height: 1.02;
  letter-spacing: -0.035em;
  font-weight: 640;
}

.viewer__short {
  margin-top: 6px;
  color: #c6d0ef;
  font-size: clamp(12px, 1.05vw, 14px);
  line-height: 1.45;
  max-width: 500px;
  display: -webkit-box;
  -webkit-line-clamp: 2;
  -webkit-box-orient: vertical;
  overflow: hidden;
}

.viewer__arrow {
  position: absolute;
  top: 42%;
  transform: translateY(-50%);
  display: inline-grid;
  place-items: center;
  width: 40px;
  height: 40px;
  border-radius: 50%;
  border: 1px solid rgba(255, 255, 255, 0.2);
  background: rgba(5, 8, 21, 0.55);
  color: #ffffff;
  backdrop-filter: blur(10px);
  cursor: pointer;
  transition: background 0.2s, border-color 0.2s, transform 0.2s;
  z-index: 3;
}

.viewer__arrow:hover {
  background: rgba(66, 245, 230, 0.22);
  border-color: rgba(66, 245, 230, 0.55);
}

.viewer__arrow--prev { left: 14px; }
.viewer__arrow--next { right: 14px; }

.viewer__progress {
  position: absolute;
  top: 16px;
  left: 50%;
  transform: translateX(-50%);
  display: flex;
  gap: 5px;
  z-index: 2;
}

.viewer__bar {
  width: 20px;
  height: 4px;
  padding: 0;
  border: 0;
  border-radius: 999px;
  background: rgba(255, 255, 255, 0.26);
  overflow: hidden;
  cursor: pointer;
  transition: width 0.25s;
}

.viewer__bar.is-active {
  width: 34px;
  background: rgba(255, 255, 255, 0.22);
}

.viewer__bar-fill {
  display: block;
  height: 100%;
  width: 100%;
  border-radius: inherit;
  background: linear-gradient(90deg, var(--cyan), #b8a2ff);
  transform-origin: left center;
  animation: bar-fill 5.6s linear forwards;
}

.viewer__bar.is-paused .viewer__bar-fill {
  animation-play-state: paused;
}

@keyframes bar-fill {
  from { transform: scaleX(0); }
  to { transform: scaleX(1); }
}

.viewer__thumbs {
  display: grid;
  grid-template-columns: repeat(6, minmax(0, 1fr));
  gap: 7px;
  margin-top: 10px;
}

.viewer__thumb {
  position: relative;
  display: flex;
  flex-direction: column;
  gap: 5px;
  padding: 0;
  border: 0;
  background: none;
  cursor: pointer;
  text-align: left;
  opacity: 0.6;
  transition: opacity 0.25s, transform 0.25s;
}

.viewer__thumb img {
  width: 100%;
  height: auto;
  aspect-ratio: 20 / 9;
  object-fit: cover;
  border-radius: 8px;
  border: 1px solid rgba(255, 255, 255, 0.12);
  transition: border-color 0.25s, box-shadow 0.25s;
}

.viewer__thumb:hover {
  opacity: 0.92;
}

.viewer__thumb.is-active {
  opacity: 1;
  transform: translateY(-1px);
}

.viewer__thumb.is-active img {
  border-color: rgba(66, 245, 230, 0.75);
  box-shadow: 0 0 0 2px rgba(66, 245, 230, 0.18), 0 6px 16px rgba(0, 0, 0, 0.35);
}

.viewer__thumb-name {
  font-size: 10px;
  font-weight: 500;
  color: var(--muted);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
  line-height: 1.2;
}

.viewer__thumb.is-active .viewer__thumb-name {
  color: var(--text);
}

.viewer-fade-enter-active,
.viewer-fade-leave-active {
  transition: opacity 0.42s ease, transform 0.6s var(--ease-out);
}

.viewer-fade-enter-from {
  opacity: 0;
  transform: scale(1.035);
}

.viewer-fade-leave-to {
  opacity: 0;
  transform: scale(0.985);
}

/* Floating chips */
.float-chip {
  position: absolute;
  z-index: 4;
  display: inline-flex;
  align-items: center;
  gap: 8px;
  padding: 9px 13px;
  border-radius: 12px;
  font-size: 11.5px;
  color: #dfe6ff;
  white-space: nowrap;
  box-shadow: 0 14px 34px rgba(0, 0, 0, 0.38);
  pointer-events: none;
}

.float-chip b {
  color: var(--cyan);
  font-weight: 650;
}

.float-chip svg {
  color: var(--gold);
}

.float-chip--one {
  top: -20px;
  left: -18px;
}

.float-chip--two {
  top: -20px;
  right: -12px;
  border-color: rgba(255, 92, 184, 0.22);
  font-family: var(--font-mono);
  font-size: 10px;
  letter-spacing: 0.02em;
}

/* Stats */
.hero__stats {
  margin-top: 68px;
  display: grid;
  grid-template-columns: repeat(6, minmax(0, 1fr));
  border-radius: 22px;
  padding: 22px 8px;
  background: linear-gradient(180deg, rgba(16, 21, 46, 0.58), rgba(9, 12, 28, 0.52));
}

.hero-stat {
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 4px;
  text-align: center;
  padding: 2px 12px;
  position: relative;
}

.hero-stat + .hero-stat::before {
  content: '';
  position: absolute;
  left: 0;
  top: 14%;
  bottom: 14%;
  width: 1px;
  background: linear-gradient(180deg, transparent, rgba(146, 164, 255, 0.25), transparent);
}

.hero-stat__value {
  font-size: clamp(26px, 2.7vw, 36px);
  font-weight: 700;
  line-height: 1;
  letter-spacing: -0.04em;
  background: linear-gradient(120deg, #9dfcf5, #a995ff 55%, #ff8acb);
  -webkit-background-clip: text;
  background-clip: text;
  color: transparent;
}

.hero-stat__label {
  font-size: 11.5px;
  color: var(--muted);
  font-weight: 500;
  letter-spacing: 0.01em;
}

/* Responsive */
@media (max-width: 1120px) {
  .hero__grid {
    grid-template-columns: 1fr;
    gap: 44px;
  }
  .hero__copy {
    max-width: 760px;
  }
  .hero__lead {
    max-width: 640px;
  }
  .float-chip--one {
    left: 8px;
    top: -16px;
  }
  .float-chip--two {
    right: 8px;
    top: -16px;
  }
  .hero__stats {
    margin-top: 46px;
  }
}

@media (max-width: 820px) {
  .hero {
    padding-top: 118px;
  }
  .hero__stats {
    grid-template-columns: repeat(3, minmax(0, 1fr));
    row-gap: 20px;
    padding: 20px 6px;
  }
  .hero-stat:nth-child(4)::before {
    display: none;
  }
  .float-chip {
    display: none;
  }
}

@media (max-width: 640px) {
  .hero {
    padding-top: 102px;
    padding-bottom: 30px;
  }
  .hero__grid {
    gap: 32px;
  }
  .hero__title {
    font-size: clamp(40px, 12vw, 56px);
  }
  .hero__lead {
    font-size: 15.5px;
    margin-top: 18px;
  }
  .hero__actions {
    margin-top: 24px;
  }
  .hero__actions .btn {
    flex: 1 1 auto;
  }
  .viewer {
    padding: 7px;
    border-radius: 22px;
  }
  .viewer__screen {
    border-radius: 16px;
  }
  .viewer__arrow {
    width: 34px;
    height: 34px;
  }
  .viewer__arrow--prev { left: 8px; }
  .viewer__arrow--next { right: 8px; }
  .viewer__progress {
    display: none;
  }
  .viewer__caption {
    max-width: 88%;
    bottom: 8%;
  }
  .viewer__short {
    display: none;
  }
  .viewer__thumbs {
    gap: 5px;
    margin-top: 7px;
  }
  .viewer__thumb-name {
    display: none;
  }
  .viewer__thumb img {
    border-radius: 6px;
  }
  .hero-stat__label {
    font-size: 10.5px;
  }
  .hero-stat__value {
    font-size: 28px;
  }
}

@media (max-width: 420px) {
  .float-chip {
    display: none;
  }
  .hero__meta {
    gap: 8px 14px;
    font-size: 12px;
  }
}
</style>
