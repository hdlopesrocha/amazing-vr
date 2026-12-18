<script setup>
import { computed, onBeforeUnmount, onMounted, reactive, ref } from 'vue';
import {
  Activity,
  Check,
  ChevronRight,
  Compass,
  Copy,
  Mic,
  Move3d,
  Play,
  Radio,
  Rotate3d,
  RotateCcw,
  Terminal,
  Zap,
} from 'lucide-vue-next';
import { copyText } from '../utils/clipboard';

const sources = [
  {
    icon: Compass,
    name: 'Rotation vector',
    meta: 'TYPE_ROTATION_VECTOR',
    text: 'Fused orientation remapped into the current display rotation. The first real sample aligns the stage; every later sample follows relative head motion.',
    accent: '#42f5e6',
  },
  {
    icon: Rotate3d,
    name: 'Gyroscope',
    meta: 'TYPE_GYROSCOPE · rad/s',
    text: 'Angular velocity drives V, adds rotational energy and feeds the reversal detector for the Mass buffer.',
    accent: '#ff5cb8',
  },
  {
    icon: Activity,
    name: 'Accelerometer',
    meta: 'TYPE_ACCELEROMETER · m/s²',
    text: 'Gravity deviation doubles as a shake signal when linear acceleration is unavailable — tilt also re-levels the rotation matrix.',
    accent: '#ffc857',
  },
  {
    icon: Move3d,
    name: 'Linear acceleration',
    meta: 'TYPE_LINEAR_ACCELERATION',
    text: 'Proper acceleration (gravity removed) measures shaking and sharp direction changes; negative dot products raise Mass.',
    accent: '#9b7bff',
  },
  {
    icon: Mic,
    name: 'Microphone / music file',
    meta: 'AudioRecord or MediaPlayer + Visualizer · FFT',
    text: 'Optional fifth input: microphone or a picked audio file yields level, bass, mid, treble and beat onset that drive the same A/A1–A3 signals, MOD sources and Alchemy buffers. Without it the 120 BPM synth clock takes over.',
    accent: '#5cc8ff',
  },
];

const pipeline = [
  { label: 'Sensors', sub: '4 streams · ~60 Hz' },
  { label: 'Aligned frame', sub: 'remap + smoothing' },
  { label: 'Gesture params', sub: 'V · Reversal · Smoothness' },
  { label: 'Alchemy buffers', sub: 'Heat · Mass · Flow · Light' },
];

const adbSnippet = `adb emu sensor set gyroscope 2.2:0.4:0
adb emu sensor set gyroscope -2.4:-0.5:0
adb emu sensor set acceleration 0:14.5:7.5
# then restore
adb emu sensor set gyroscope 0:0:0
adb emu sensor set acceleration 0:9.77631:0.812349`;

const copiedAdb = ref(false);
async function copyAdb() {
  if (await copyText(adbSnippet)) {
    copiedAdb.value = true;
    setTimeout(() => (copiedAdb.value = false), 1800);
  }
}

// ---------------------------------------------------------------------------
// Simulated telemetry preview — mirrors the native energy model closely enough
// to make the sensor-to-visual mapping tangible without needing a device.
// ---------------------------------------------------------------------------
const CIRC = 2 * Math.PI * 46;
const HISTORY = 64;

const telemetry = reactive({
  gyro: 0.02,
  accel: 0,
  yaw: 0,
  pitch: 0,
  heat: 0.2,
  mass: 0.14,
  flow: 0.34,
  light: 0.21,
  status: 'IDLE',
});

const history = ref(new Array(HISTORY).fill(0));
const shakeUntil = ref(0);
const nowTick = ref(0);

let rafId = 0;
let last = 0;
let lastSample = 0;
let shakeStart = -1e9;
let targetGyro = 0.02;
let targetAccel = 0;
let targetYaw = 0;
let targetPitch = 0;
let reversal = 0;
let prevGyro = 0;
let sampleCounter = 0;

const shaking = computed(() => nowTick.value < shakeUntil.value);

const gyroNorm = computed(() => Math.max(0, Math.min(1, Math.abs(telemetry.gyro) / 3)));
const gaugeOffset = computed(() => CIRC * (1 - Math.max(0.03, gyroNorm.value)));

const wavePoints = computed(() => {
  const arr = history.value;
  const w = 320;
  const h = 82;
  const mid = h / 2;
  return arr
    .map((v, i) => {
      const x = (i / (arr.length - 1)) * w;
      const y = mid - Math.max(-1, Math.min(1, v / 3)) * (mid - 9);
      return `${x.toFixed(1)},${y.toFixed(1)}`;
    })
    .join(' ');
});

function triggerShake() {
  shakeStart = performance.now();
  shakeUntil.value = shakeStart + 2500;
  telemetry.status = 'SHAKING';
}

function resetSim() {
  shakeStart = -1e9;
  shakeUntil.value = 0;
  targetGyro = 0.02;
  targetAccel = 0;
  targetYaw = 0;
  targetPitch = 0;
  reversal = 0;
  prevGyro = 0;
  telemetry.gyro = 0.02;
  telemetry.accel = 0;
  telemetry.yaw = 0;
  telemetry.pitch = 0;
  telemetry.heat = 0.2;
  telemetry.mass = 0.14;
  telemetry.flow = 0.34;
  telemetry.light = 0.21;
  telemetry.status = 'IDLE';
  history.value = new Array(HISTORY).fill(0);
}

function loop(ts) {
  if (!last) last = ts;
  const dt = Math.min(0.05, Math.max(0.001, (ts - last) / 1000));
  last = ts;

  const t = (ts - shakeStart) / 1000;
  let activePhase = 'IDLE';
  if (t >= 0 && t < 2.5) {
    if (t < 0.55) {
      targetGyro = 1.4 + 0.9 * Math.sin(t * 14);
      targetAccel = 4 + 3.2 * Math.abs(Math.sin(t * 17));
      activePhase = 'SPIN UP';
    } else if (t < 1.25) {
      targetGyro = -2.4 + 0.35 * Math.sin(t * 21);
      targetAccel = 11.2 + 3.2 * Math.abs(Math.sin(t * 23));
      activePhase = 'REVERSAL · SHAKE';
    } else if (t < 1.9) {
      targetGyro = 1.2 * Math.sin(t * 7.5);
      targetAccel = 5 + 4 * Math.abs(Math.sin(t * 15));
      activePhase = 'SETTLING';
    } else {
      targetGyro = 0.15 * Math.sin(t * 5);
      targetAccel = 0;
      activePhase = 'COASTING';
    }
    targetYaw = Math.max(-62, Math.min(62, targetYaw + targetGyro * 21 * dt));
    targetPitch = Math.sin(t * 4.2) * 9 * Math.exp(-0.55 * Math.max(0, t - 0.4));
  } else {
    targetGyro = 0.02 + 0.018 * Math.sin(ts * 0.0012);
    targetAccel = 0;
    targetYaw += (0 - targetYaw) * Math.min(1, dt * 1.5);
    targetPitch += (0 - targetPitch) * Math.min(1, dt * 1.5);
    telemetry.status = 'IDLE';
  }
  if (activePhase !== 'IDLE') telemetry.status = activePhase;

  const k = 1 - Math.exp(-dt * 11);
  telemetry.gyro += (targetGyro - telemetry.gyro) * k;
  telemetry.accel += (targetAccel - telemetry.accel) * k;
  telemetry.yaw += (targetYaw - telemetry.yaw) * k;
  telemetry.pitch += (targetPitch - telemetry.pitch) * k;

  // Reversal detector, as in the native motion model.
  if (Math.abs(targetGyro) > 1.2 && prevGyro * targetGyro < -0.5) reversal = 1;
  prevGyro = targetGyro;
  reversal *= Math.exp(-dt * 1.7);

  const gyroC = Math.min(1, Math.abs(telemetry.gyro) / 3);
  const linC = Math.min(1, telemetry.accel / 8);
  const V = Math.min(1, Math.max(0, 0.05 + 0.62 * gyroC + 0.55 * linC));

  telemetry.heat = Math.min(1, Math.max(0, telemetry.heat + (0.01 + 0.48 * V) * dt * 0.55)) * Math.exp(-0.12 * dt);
  telemetry.mass = Math.min(1, Math.max(0, telemetry.mass + (0.005 + 1.55 * reversal + 0.12 * linC) * dt)) * Math.exp(-0.14 * dt);
  telemetry.flow = Math.min(1, Math.max(0, telemetry.flow + (0.006 + 0.2 * V) * dt)) * Math.exp(-0.11 * dt);
  telemetry.light = Math.min(1, Math.max(0, telemetry.light + (0.006 + 0.13 * V + 0.03 * Math.abs(telemetry.gyro)) * dt)) * Math.exp(-0.13 * dt);

  if (ts - lastSample > 42) {
    lastSample = ts;
    const arr = history.value.slice(1);
    arr.push(telemetry.gyro);
    history.value = arr;
  }
  if (sampleCounter++ % 6 === 0) nowTick.value = ts;

  rafId = requestAnimationFrame(loop);
}

onMounted(() => {
  rafId = requestAnimationFrame(loop);
});

onBeforeUnmount(() => {
  cancelAnimationFrame(rafId);
});

const bars = computed(() => [
  { key: 'heat', label: 'HEAT', value: telemetry.heat, color: '#ff8a4c' },
  { key: 'mass', label: 'MASS', value: telemetry.mass, color: '#ffc857' },
  { key: 'flow', label: 'FLOW', value: telemetry.flow, color: '#42f5e6' },
  { key: 'light', label: 'LIGHT', value: telemetry.light, color: '#ff5cb8' },
]);
</script>

<template>
  <section id="sensors" class="section sensors">
    <div class="container sensors__grid">
      <!-- Explanation -->
      <div class="sensors__copy">
        <div class="section-head" v-reveal>
          <span class="eyebrow eyebrow--magenta">Gyroscope &amp; motion</span>
          <h2 class="section-title">The phone is <em>the controller.</em></h2>
          <p class="section-lead">
            Four Android sensor streams become camera motion, particle velocity and the four Alchemy
            energy buffers. Tilt to look around a world-anchored stage; spin, shake and reverse direction to
            charge Heat, Mass, Flow and Light — or switch the audio input to your microphone or a picked
            music file and let the beat, bass, mids and highs drive the same signals.
          </p>
        </div>

        <div class="sources">
          <article
            v-for="(src, i) in sources"
            :key="src.name"
            class="source glass"
            :style="{ '--accent': src.accent }"
            v-reveal="i * 60"
          >
            <div class="source__icon">
              <component :is="src.icon" :size="19" />
            </div>
            <div>
              <h3 class="source__name">{{ src.name }}</h3>
              <span class="source__meta mono">{{ src.meta }}</span>
              <p class="source__text">{{ src.text }}</p>
            </div>
          </article>
        </div>

        <div class="pipeline" v-reveal>
          <template v-for="(step, i) in pipeline" :key="step.label">
            <div class="pipeline__step">
              <span class="pipeline__label">{{ step.label }}</span>
              <span class="pipeline__sub mono">{{ step.sub }}</span>
            </div>
            <ChevronRight v-if="i < pipeline.length - 1" :size="16" class="pipeline__arrow" />
          </template>
        </div>

        <div class="adb" v-reveal>
          <div class="adb__head">
            <span class="mono"><Terminal :size="14" /> Drive it from ADB</span>
            <button type="button" class="adb__copy mono" @click="copyAdb" :aria-label="copiedAdb ? 'Commands copied' : 'Copy ADB commands'">
              <Check v-if="copiedAdb" :size="13" />
              <Copy v-else :size="13" />
              {{ copiedAdb ? 'Copied' : 'Copy' }}
            </button>
          </div>
          <pre><code>{{ adbSnippet }}</code></pre>
          <p class="adb__note">
            On a real phone just tilt and shake. The first real rotation-vector sample defines “stage forward”
            so launch always faces the scene; drag adds an extra look offset on top of the sensor pose.
          </p>
        </div>
      </div>

      <!-- Telemetry instrument -->
      <div class="telemetry-wrap" v-reveal="140">
        <div class="telemetry glass">
          <div class="telemetry__head">
            <div class="telemetry__title">
              <span class="telemetry__dot" :class="{ 'is-active': shaking }"></span>
              <span class="mono">SENSOR TELEMETRY</span>
              <span class="telemetry__badge mono">SIMULATED PREVIEW</span>
            </div>
            <span class="telemetry__status mono" :class="{ 'is-active': shaking }">{{ telemetry.status }}</span>
          </div>

          <div class="telemetry__top">
            <div class="gauge">
              <svg viewBox="0 0 120 120" class="gauge__svg" aria-hidden="true">
                <defs>
                  <linearGradient id="gauge-grad" x1="0" y1="0" x2="1" y2="1">
                    <stop offset="0" stop-color="#42f5e6" />
                    <stop offset="0.55" stop-color="#9b7bff" />
                    <stop offset="1" stop-color="#ff5cb8" />
                  </linearGradient>
                </defs>
                <circle cx="60" cy="60" r="46" class="gauge__track" />
                <circle
                  cx="60"
                  cy="60"
                  r="46"
                  class="gauge__value"
                  stroke="url(#gauge-grad)"
                  :stroke-dasharray="CIRC"
                  :stroke-dashoffset="gaugeOffset"
                  transform="rotate(-90 60 60)"
                />
              </svg>
              <div class="gauge__center">
                <span class="gauge__num mono">{{ Math.abs(telemetry.gyro).toFixed(2) }}</span>
                <span class="gauge__unit mono">rad/s · gyro</span>
              </div>
            </div>

            <div class="readouts">
              <div class="readout">
                <span class="readout__label mono">ACCELERATION</span>
                <span class="readout__value mono">{{ telemetry.accel.toFixed(1) }}<small>m/s²</small></span>
              </div>
              <div class="readout-row">
                <div class="readout">
                  <span class="readout__label mono">YAW</span>
                  <span class="readout__value readout__value--sm mono">{{ telemetry.yaw >= 0 ? '+' : '−' }}{{ Math.abs(telemetry.yaw).toFixed(0) }}°</span>
                </div>
                <div class="readout">
                  <span class="readout__label mono">PITCH</span>
                  <span class="readout__value readout__value--sm mono">{{ telemetry.pitch >= 0 ? '+' : '−' }}{{ Math.abs(telemetry.pitch).toFixed(0) }}°</span>
                </div>
              </div>
              <div class="readout">
                <span class="readout__label mono">MOTION PARAMS</span>
                <span class="readout__chips mono">
                  <span>V {{ Math.max(0.05, Math.min(1, 0.05 + 0.62 * gyroNorm + 0.55 * Math.min(1, telemetry.accel / 8))).toFixed(2) }}</span>
                  <span :class="{ 'is-hot': telemetry.mass > 0.35 }">REVERSAL</span>
                </span>
              </div>
            </div>
          </div>

          <div class="scope">
            <div class="scope__head">
              <span class="mono">GYRO TRACE</span>
              <span class="mono">−3 … +3 rad/s</span>
            </div>
            <svg viewBox="0 0 320 82" preserveAspectRatio="none" class="scope__svg" aria-hidden="true">
              <defs>
                <linearGradient id="scope-grad" x1="0" y1="0" x2="1" y2="0">
                  <stop offset="0" stop-color="#42f5e6" stop-opacity="0.25" />
                  <stop offset="0.5" stop-color="#42f5e6" />
                  <stop offset="1" stop-color="#ff5cb8" />
                </linearGradient>
                <linearGradient id="scope-fill" x1="0" y1="0" x2="0" y2="1">
                  <stop offset="0" stop-color="#42f5e6" stop-opacity="0.2" />
                  <stop offset="1" stop-color="#42f5e6" stop-opacity="0" />
                </linearGradient>
              </defs>
              <line x1="0" y1="41" x2="320" y2="41" class="scope__axis" />
              <line x1="0" y1="20" x2="320" y2="20" class="scope__gridline" />
              <line x1="0" y1="62" x2="320" y2="62" class="scope__gridline" />
              <polygon :points="`0,41 ${wavePoints} 320,41`" fill="url(#scope-fill)" />
              <polyline :points="wavePoints" fill="none" stroke="url(#scope-grad)" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round" />
            </svg>
          </div>

          <div class="energies">
            <div v-for="bar in bars" :key="bar.key" class="energy">
              <div class="energy__head">
                <span class="energy__label mono" :style="{ color: bar.color }">{{ bar.label }}</span>
                <span class="energy__value mono">{{ bar.value.toFixed(2) }}</span>
              </div>
              <div class="energy__track">
                <span
                  class="energy__fill"
                  :style="{ width: `${Math.max(0, Math.min(1, bar.value)) * 100}%`, background: bar.color, boxShadow: `0 0 12px ${bar.color}` }"
                ></span>
              </div>
            </div>
          </div>

          <div class="telemetry__actions">
            <button type="button" class="btn btn-primary btn-sm" @click="triggerShake">
              <Zap v-if="!shaking" :size="15" />
              <Radio v-else :size="15" class="spin-slow" />
              {{ shaking ? 'Shaking…' : 'Simulate a spin + reversal' }}
            </button>
            <button type="button" class="btn btn-ghost btn-sm" @click="resetSim">
              <RotateCcw :size="14" /> Reset
            </button>
            <span class="telemetry__hint mono"><Play :size="11" /> same leaky energy model as the app</span>
          </div>
        </div>
      </div>
    </div>
  </section>
</template>

<style scoped>
.sensors {
  overflow: hidden;
}

.sensors__grid {
  display: grid;
  grid-template-columns: minmax(0, 1.04fr) minmax(0, 0.96fr);
  gap: 54px;
  align-items: center;
}

.sensors__copy,
.telemetry-wrap {
  min-width: 0;
}

.sources {
  display: grid;
  grid-template-columns: repeat(2, minmax(0, 1fr));
  gap: 12px;
}

.source {
  display: flex;
  gap: 13px;
  padding: 15px 15px 14px;
  border-radius: 18px;
  background: linear-gradient(160deg, rgba(18, 23, 50, 0.64), rgba(10, 13, 30, 0.68));
  transition: border-color 0.3s, transform 0.3s var(--ease-out);
}

.source:hover {
  border-color: color-mix(in srgb, var(--accent) 38%, transparent);
  transform: translateY(-2px);
}

.source__icon {
  flex: none;
  width: 36px;
  height: 36px;
  display: grid;
  place-items: center;
  border-radius: 11px;
  background: color-mix(in srgb, var(--accent) 12%, transparent);
  border: 1px solid color-mix(in srgb, var(--accent) 28%, transparent);
  color: var(--accent);
}

.source__name {
  font-size: 15.5px;
  font-weight: 600;
  letter-spacing: -0.015em;
  line-height: 1.2;
}

.source__meta {
  display: block;
  margin-top: 4px;
  font-size: 9.5px;
  font-weight: 500;
  letter-spacing: 0.03em;
  color: color-mix(in srgb, var(--accent) 55%, var(--faint));
}

.source__text {
  margin-top: 7px;
  color: var(--muted);
  font-size: 12.5px;
  line-height: 1.55;
}

.pipeline {
  display: flex;
  align-items: center;
  gap: 5px;
  margin-top: 14px;
  padding: 12px 14px;
  border-radius: 16px;
  border: 1px solid rgba(130, 146, 255, 0.14);
  background: rgba(12, 15, 34, 0.5);
  overflow-x: auto;
  scrollbar-width: none;
  max-width: 100%;
  min-width: 0;
}

.pipeline::-webkit-scrollbar {
  display: none;
}

.pipeline__step {
  display: flex;
  flex-direction: column;
  gap: 2px;
  min-width: max-content;
}

.pipeline__label {
  font-size: 12px;
  font-weight: 600;
  color: #e7ecff;
}

.pipeline__sub {
  font-size: 9.5px;
  color: var(--faint);
  letter-spacing: 0.01em;
}

.pipeline__arrow {
  color: var(--faint);
  flex: none;
  margin: 0 3px;
}

.adb {
  margin-top: 14px;
  border-radius: 16px;
  border: 1px solid rgba(130, 146, 255, 0.16);
  background: rgba(7, 10, 24, 0.72);
  overflow: hidden;
}

.adb__head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 10px 14px;
  border-bottom: 1px solid rgba(130, 146, 255, 0.12);
  font-size: 10.5px;
  font-weight: 600;
  letter-spacing: 0.08em;
  text-transform: uppercase;
  color: var(--cyan);
}

.adb__head > span {
  display: inline-flex;
  align-items: center;
  gap: 7px;
}

.adb__copy {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 4px 8px;
  border-radius: 7px;
  border: 1px solid rgba(130, 146, 255, 0.18);
  background: rgba(255, 255, 255, 0.04);
  color: var(--muted);
  font-size: 9.5px;
  cursor: pointer;
  transition: color 0.2s, border-color 0.2s;
}

.adb__copy:hover {
  color: var(--text);
  border-color: rgba(66, 245, 230, 0.4);
}

.adb pre {
  margin: 0;
  padding: 12px 14px;
  overflow-x: auto;
  font-family: var(--font-mono);
  font-size: 11px;
  line-height: 1.7;
  color: #c9d5f5;
  scrollbar-width: thin;
}

.adb__note {
  padding: 0 14px 13px;
  color: var(--faint);
  font-size: 11.5px;
  line-height: 1.55;
}

/* Telemetry instrument */
.telemetry-wrap {
  position: relative;
}

.telemetry-wrap::before {
  content: '';
  position: absolute;
  inset: 8% -6% 8% -6%;
  background: radial-gradient(closest-side, rgba(66, 245, 230, 0.16), rgba(155, 123, 255, 0.12) 55%, transparent 75%);
  filter: blur(30px);
  z-index: -1;
}

.telemetry {
  width: 100%;
  border-radius: 26px;
  padding: 18px 18px 17px;
  background: linear-gradient(160deg, rgba(18, 23, 52, 0.86), rgba(8, 11, 26, 0.9));
  border: 1px solid rgba(146, 164, 255, 0.24);
  box-shadow: 0 30px 80px rgba(0, 0, 0, 0.45);
  position: relative;
  overflow: hidden;
}

.telemetry::before {
  content: '';
  position: absolute;
  inset: 0;
  border-radius: inherit;
  padding: 1px;
  background: linear-gradient(135deg, rgba(66, 245, 230, 0.5), transparent 30%, transparent 70%, rgba(255, 92, 184, 0.4));
  -webkit-mask: linear-gradient(#000 0 0) content-box, linear-gradient(#000 0 0);
  -webkit-mask-composite: xor;
  mask-composite: exclude;
  pointer-events: none;
}

.telemetry__head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  padding-bottom: 13px;
  border-bottom: 1px solid rgba(130, 146, 255, 0.14);
}

.telemetry__title {
  display: flex;
  align-items: center;
  gap: 8px;
  font-size: 10.5px;
  font-weight: 600;
  letter-spacing: 0.08em;
  color: #e9edff;
  flex-wrap: wrap;
}

.telemetry__dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: var(--cyan);
  box-shadow: 0 0 10px var(--cyan);
}

.telemetry__dot.is-active {
  background: var(--gold);
  box-shadow: 0 0 12px var(--gold);
}

.telemetry__badge {
  padding: 3px 6px;
  border-radius: 5px;
  border: 1px solid rgba(255, 200, 87, 0.25);
  background: rgba(255, 200, 87, 0.08);
  color: #ffd98f;
  font-size: 8.5px;
  letter-spacing: 0.06em;
}

.telemetry__status {
  font-size: 9.5px;
  font-weight: 600;
  letter-spacing: 0.07em;
  color: var(--faint);
  white-space: nowrap;
}

.telemetry__status.is-active {
  color: var(--gold);
}

.telemetry__top {
  display: flex;
  align-items: center;
  gap: 20px;
  padding: 18px 2px 14px;
}

.gauge {
  position: relative;
  width: 142px;
  height: 142px;
  flex: none;
}

.gauge__svg {
  width: 100%;
  height: 100%;
}

.gauge__track {
  fill: none;
  stroke: rgba(130, 146, 255, 0.15);
  stroke-width: 8;
}

.gauge__value {
  fill: none;
  stroke-width: 8;
  stroke-linecap: round;
  transition: stroke-dashoffset 0.08s linear;
}

.gauge__center {
  position: absolute;
  inset: 0;
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  gap: 2px;
}

.gauge__num {
  font-size: 27px;
  font-weight: 700;
  letter-spacing: -0.04em;
  line-height: 1;
}

.gauge__unit {
  font-size: 8.5px;
  color: var(--faint);
  letter-spacing: 0.04em;
}

.readouts {
  flex: 1;
  display: flex;
  flex-direction: column;
  gap: 11px;
  min-width: 0;
}

.readout {
  display: flex;
  flex-direction: column;
  gap: 3px;
}

.readout-row {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 12px;
}

.readout__label {
  font-size: 8.5px;
  font-weight: 600;
  letter-spacing: 0.1em;
  color: var(--faint);
}

.readout__value {
  font-size: 21px;
  font-weight: 600;
  letter-spacing: -0.03em;
  line-height: 1.1;
  color: #f1f4ff;
}

.readout__value small {
  margin-left: 5px;
  font-size: 10px;
  font-weight: 500;
  color: var(--muted);
  letter-spacing: 0;
}

.readout__value--sm {
  font-size: 17px;
}

.readout__chips {
  display: flex;
  gap: 6px;
  flex-wrap: wrap;
  font-size: 9px;
  color: var(--muted);
}

.readout__chips span {
  padding: 3px 7px;
  border-radius: 6px;
  border: 1px solid rgba(130, 146, 255, 0.16);
  background: rgba(255, 255, 255, 0.035);
}

.readout__chips span.is-hot {
  color: var(--gold);
  border-color: rgba(255, 200, 87, 0.4);
  background: rgba(255, 200, 87, 0.08);
}

.scope {
  border-radius: 14px;
  border: 1px solid rgba(130, 146, 255, 0.14);
  background: rgba(5, 8, 20, 0.58);
  padding: 9px 10px 6px;
}

.scope__head {
  display: flex;
  justify-content: space-between;
  font-size: 8.5px;
  font-weight: 600;
  letter-spacing: 0.08em;
  color: var(--faint);
  padding: 0 3px 2px;
}

.scope__svg {
  width: 100%;
  height: 82px;
  display: block;
}

.scope__axis {
  stroke: rgba(130, 146, 255, 0.25);
  stroke-width: 1;
  stroke-dasharray: 2 4;
}

.scope__gridline {
  stroke: rgba(130, 146, 255, 0.1);
  stroke-width: 1;
}

.energies {
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  gap: 12px;
  padding: 16px 2px 12px;
}

.energy__head {
  display: flex;
  align-items: baseline;
  justify-content: space-between;
  gap: 4px;
  margin-bottom: 7px;
}

.energy__label {
  font-size: 9px;
  font-weight: 600;
  letter-spacing: 0.08em;
}

.energy__value {
  font-size: 11px;
  font-weight: 600;
  color: #e9edff;
}

.energy__track {
  height: 5px;
  border-radius: 999px;
  background: rgba(130, 146, 255, 0.14);
  overflow: hidden;
}

.energy__fill {
  display: block;
  height: 100%;
  border-radius: inherit;
  transition: width 0.08s linear;
}

.telemetry__actions {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 8px;
  padding-top: 12px;
  border-top: 1px solid rgba(130, 146, 255, 0.14);
}

.telemetry__hint {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  font-size: 9px;
  color: var(--faint);
  margin-left: auto;
}

.spin-slow {
  animation: spin 1.2s linear infinite;
}

@keyframes spin {
  to { transform: rotate(360deg); }
}

@media (max-width: 1080px) {
  .sensors__grid {
    grid-template-columns: minmax(0, 1fr);
    gap: 40px;
  }
  .telemetry {
    max-width: 620px;
  }
  .telemetry-wrap {
    display: flex;
    justify-content: flex-start;
  }
}

@media (max-width: 640px) {
  .sources {
    grid-template-columns: 1fr;
  }
  .telemetry {
    padding: 14px 13px 13px;
    border-radius: 22px;
  }
  .telemetry__top {
    gap: 14px;
  }
  .gauge {
    width: 118px;
    height: 118px;
  }
  .gauge__num {
    font-size: 23px;
  }
  .readout__value {
    font-size: 18px;
  }
  .energies {
    gap: 8px;
  }
  .energy__head {
    flex-direction: column;
    gap: 1px;
  }
  .telemetry__hint {
    margin-left: 0;
    width: 100%;
  }
  .telemetry__badge {
    display: none;
  }
}

@media (max-width: 420px) {
  .telemetry {
    padding: 12px 11px 12px;
  }
  .gauge {
    width: 104px;
    height: 104px;
  }
  .gauge__num {
    font-size: 20px;
  }
  .gauge__unit {
    font-size: 7.5px;
  }
  .readout__value {
    font-size: 16px;
  }
  .readout__value--sm {
    font-size: 15px;
  }
  .readout-row {
    gap: 8px;
  }
  .telemetry__top {
    gap: 10px;
  }
}
</style>
