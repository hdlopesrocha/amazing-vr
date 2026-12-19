<script setup>
import { computed, onMounted, ref } from 'vue';
import {
  ArrowUpRight,
  Check,
  CheckCircle2,
  Copy,
  Cpu,
  Download,
  FileArchive,
  Fingerprint,
  HardDrive,
  ShieldCheck,
  Smartphone,
  Zap,
} from 'lucide-vue-next';
import { asset } from '../utils/asset';
import { copyText, shortHash } from '../utils/clipboard';

const props = defineProps({
  release: { type: Object, required: true },
});

// APK, AAB and release metadata are hosted on GitHub Releases (published by the
// "Release APK" workflow from the committed files in releases/).
const apkHref = computed(() => props.release.apk.url);
const latestHref = computed(() => props.release.apk.latestUrl);
const aabHref = computed(() => props.release.aab.url);
const sumsHref = computed(() => props.release.checksumsUrl);
const notesHref = computed(() => props.release.notesUrl);

const copied = ref('');
const isAndroid = ref(false);
let copyTimer = null;

async function copy(value, key) {
  if (await copyText(value)) {
    copied.value = key;
    clearTimeout(copyTimer);
    copyTimer = setTimeout(() => (copied.value = ''), 1900);
  }
}

onMounted(() => {
  isAndroid.value = /Android/i.test(navigator.userAgent || '');
});
</script>

<template>
  <section id="download" class="section download">
    <div class="container">
      <div class="download__panel glass" v-reveal>
        <div class="download__aura" aria-hidden="true"></div>

        <!-- Left: download -->
        <div class="download__left">
          <span class="eyebrow">Download release</span>
          <h2 class="download__title">Put the instrument <em>in your pocket.</em></h2>
          <p class="download__lead">
            One signed {{ release.apk.sizeLabel }} APK, hosted on GitHub Releases. No account, no ads, no
            network permission — just Vulkan, seventeen effects, every sensor in your phone, live
            microphone or picked-music reactivity with bass/mid/high tuning across all effects, and a world-space 3D VR scene menu.
          </p>

          <div class="download__primary">
            <a
              class="btn btn-primary btn-xl"
              :href="apkHref"
              :download="release.apk.file"
              target="_blank"
              rel="noopener"
            >
              <Download :size="20" :stroke-width="2.4" />
              <span class="download__btn-copy">
                <b>Download APK</b>
                <small class="mono">{{ release.apk.file }} · {{ release.apk.sizeLabel }}</small>
              </span>
            </a>
            <div class="download__alt">
              <a
                class="btn btn-soft btn-sm"
                :href="latestHref"
                :download="release.apk.latestFile"
                target="_blank"
                rel="noopener"
              >
                <Download :size="15" />
                <span class="mono">{{ release.apk.latestFile }}</span> · latest alias
              </a>
              <a
                class="btn btn-ghost btn-sm"
                :href="aabHref"
                :download="release.aab.file"
                target="_blank"
                rel="noopener"
              >
                <FileArchive :size="15" />
                <span class="mono">{{ release.aab.file }}</span>
              </a>
              <a class="text-link mono" :href="sumsHref" target="_blank" rel="noopener">
                SHA256SUMS <ArrowUpRight :size="13" />
              </a>
              <a class="text-link mono" :href="notesHref" target="_blank" rel="noopener">
                Release notes <ArrowUpRight :size="13" />
              </a>
            </div>
          </div>

          <div class="hashbox">
            <div class="hashbox__head">
              <span class="mono">APK SHA-256</span>
              <button type="button" class="hashbox__copy mono" @click="copy(release.apk.sha256, 'apk')">
                <Check v-if="copied === 'apk'" :size="13" />
                <Copy v-else :size="13" />
                {{ copied === 'apk' ? 'Copied' : 'Copy checksum' }}
              </button>
            </div>
            <code class="hashbox__value">{{ release.apk.sha256 }}</code>
          </div>

          <div class="cert-line">
            <Fingerprint :size="14" />
            <span class="mono">SIGNER CERT SHA-256</span>
            <code class="mono">{{ shortHash(release.certSha256, 16, 12) }}</code>
            <button type="button" class="cert-line__copy" :aria-label="copied === 'cert' ? 'Certificate fingerprint copied' : 'Copy certificate fingerprint'" @click="copy(release.certSha256, 'cert')">
              <Check v-if="copied === 'cert'" :size="13" />
              <Copy v-else :size="13" />
            </button>
          </div>

          <div class="req-chips">
            <span><Smartphone :size="14" /> Android 9+ · API 28–35</span>
            <span><Cpu :size="14" /> arm64-v8a + x86_64</span>
            <span><HardDrive :size="14" /> {{ release.apk.sizeLabel }}</span>
            <span><ShieldCheck :size="14" /> v2 signed · zipalign</span>
          </div>
        </div>

        <!-- Right: install & proof -->
        <div class="download__right">
          <div class="install">
            <div class="install__head">
              <span class="mono"><Zap :size="14" /> INSTALL IN THREE STEPS</span>
              <span v-if="isAndroid" class="install__os mono">ANDROID DETECTED</span>
            </div>
            <ol class="install__steps">
              <li>
                <span class="install__num mono">1</span>
                <div>
                  <b>Download the signed APK</b>
                  <p>
                    Tap “Download APK” to fetch <span class="mono">{{ release.apk.file }}</span> from GitHub
                    Releases. <span class="mono">{{ release.apk.latestFile }}</span> is the same APK under a
                    moving latest tag.
                  </p>
                </div>
              </li>
              <li>
                <span class="install__num mono">2</span>
                <div>
                  <b>Open it on the device</b>
                  <p>If Android asks, allow installs from this source for this one file, then tap Install.</p>
                </div>
              </li>
              <li>
                <span class="install__num mono">3</span>
                <div>
                  <b>Launch and move</b>
                  <p>No account needed. Allow microphone access only if you enable mic reactivity; picked
                    music files use the system file picker. Tilt, spin, shake or play music to charge the
                    energy bars, and tap once in VR to open the 3D gaze scene menu.</p>
                </div>
              </li>
            </ol>
          </div>

          <div class="verified">
            <h3 class="mono">VERIFIED AT PUBLICATION</h3>
            <ul>
              <li><CheckCircle2 :size="15" /> APK Signature Scheme v2 · RSA 4096</li>
              <li><CheckCircle2 :size="15" /> zipalign 4-byte · debuggable = false</li>
              <li><CheckCircle2 :size="15" /> Release build verified: manifest, assets, v2 signature, zipalign</li>
              <li><CheckCircle2 :size="15" /> 28 packaged shader binaries hash-matched to source assets</li>
            </ul>
          </div>

          <figure class="download__preview">
            <img
              :src="asset('media/outputs/controls_panel.webp')"
              alt="In-app live controls drawer with sliders for Time Dilation, Motion Reactivity, Bloom, Exposure and post toggles"
              width="1600"
              height="720"
              loading="lazy"
              decoding="async"
            />
            <figcaption class="mono">IN-APP CONTROLS · TIME DILATION · BLOOM · DEPTH · LUT · MIRROR · FADER</figcaption>
          </figure>
        </div>
      </div>

      <p class="download__foot">
        Hosted on GitHub Releases:
        <a class="mono download__foot-link" :href="release.releaseUrl" target="_blank" rel="noopener">{{ release.repo }} · {{ release.tag }} ↗</a>.
        <span class="mono">{{ release.apk.file }}</span> is pinned to {{ release.tag }};
        <span class="mono">{{ release.apk.latestFile }}</span> always resolves to the newest release. The
        signed AAB is provided for Play Console uploads. Package
        <span class="mono">{{ release.package }}</span> · versionCode {{ release.versionCode }} · built
        {{ release.apkModified }}.
      </p>
    </div>
  </section>
</template>

<style scoped>
.download {
  padding-bottom: 96px;
}

.download__panel {
  position: relative;
  display: grid;
  grid-template-columns: minmax(0, 1.02fr) minmax(0, 0.98fr);
  gap: 40px;
  padding: 40px 38px 36px;
  border-radius: 30px;
  background: linear-gradient(155deg, rgba(20, 26, 58, 0.86), rgba(8, 11, 26, 0.94));
  border-color: rgba(146, 164, 255, 0.26);
  overflow: hidden;
  box-shadow: 0 40px 100px rgba(0, 0, 0, 0.45);
}

.download__aura {
  position: absolute;
  top: -180px;
  left: -120px;
  width: 560px;
  height: 560px;
  background: radial-gradient(circle, rgba(66, 245, 230, 0.22), rgba(155, 123, 255, 0.16) 45%, transparent 70%);
  filter: blur(50px);
  pointer-events: none;
}

.download__left,
.download__right {
  position: relative;
  z-index: 1;
}

.download__title {
  margin-top: 16px;
  font-size: clamp(34px, 4.2vw, 54px);
  line-height: 1.0;
  letter-spacing: -0.04em;
  font-weight: 630;
  max-width: 560px;
}

.download__title em {
  font-style: normal;
  color: var(--muted);
  font-weight: 420;
}

.download__lead {
  margin-top: 18px;
  max-width: 520px;
  color: var(--muted);
  font-size: 15.5px;
  line-height: 1.66;
}

.download__primary {
  margin-top: 28px;
  display: flex;
  flex-direction: column;
  gap: 12px;
  align-items: flex-start;
}

.btn-xl {
  padding: 15px 26px 15px 22px;
  font-size: 16px;
  border-radius: 20px;
}

.download__btn-copy {
  display: flex;
  flex-direction: column;
  align-items: flex-start;
  line-height: 1.15;
  text-align: left;
}

.download__btn-copy b {
  font-size: 16px;
  font-weight: 650;
  letter-spacing: -0.015em;
}

.download__btn-copy small {
  font-size: 9.5px;
  font-weight: 600;
  letter-spacing: 0.02em;
  opacity: 0.72;
  margin-top: 3px;
}

.download__alt {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 8px 16px;
}

.text-link {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  font-size: 10.5px;
  font-weight: 550;
  color: var(--muted);
  letter-spacing: 0.02em;
  transition: color 0.2s;
  padding: 4px 2px;
}

.text-link:hover {
  color: var(--cyan);
}

.hashbox {
  margin-top: 24px;
  border-radius: 16px;
  border: 1px solid rgba(130, 146, 255, 0.18);
  background: rgba(5, 8, 20, 0.62);
  overflow: hidden;
}

.hashbox__head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  padding: 9px 12px 8px 14px;
  border-bottom: 1px solid rgba(130, 146, 255, 0.12);
  font-size: 9.5px;
  font-weight: 600;
  letter-spacing: 0.1em;
  color: var(--faint);
}

.hashbox__copy {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 4px 8px;
  border-radius: 7px;
  border: 1px solid rgba(130, 146, 255, 0.18);
  background: rgba(255, 255, 255, 0.04);
  color: var(--muted);
  font-size: 9.5px;
  letter-spacing: 0;
  cursor: pointer;
  transition: color 0.2s, border-color 0.2s;
}

.hashbox__copy:hover {
  color: var(--text);
  border-color: rgba(66, 245, 230, 0.4);
}

.hashbox__value {
  display: block;
  padding: 12px 14px;
  font-family: var(--font-mono);
  font-size: 12px;
  line-height: 1.65;
  color: #d8e2ff;
  word-break: break-all;
  letter-spacing: 0.01em;
}

.cert-line {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 7px;
  margin-top: 12px;
  font-size: 9px;
  color: var(--faint);
  letter-spacing: 0.05em;
}

.cert-line svg {
  color: var(--gold);
}

.cert-line code {
  color: #c6d1f0;
  font-size: 10px;
  letter-spacing: 0;
}

.cert-line__copy {
  display: inline-grid;
  place-items: center;
  width: 24px;
  height: 24px;
  border: 1px solid rgba(130, 146, 255, 0.16);
  border-radius: 7px;
  background: rgba(255, 255, 255, 0.035);
  color: var(--muted);
  cursor: pointer;
}

.cert-line__copy:hover {
  color: var(--cyan);
}

.req-chips {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
  margin-top: 20px;
}

.req-chips span {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 6px 10px;
  border-radius: 9px;
  border: 1px solid rgba(130, 146, 255, 0.15);
  background: rgba(255, 255, 255, 0.03);
  color: #b9c4e5;
  font-size: 11.5px;
  white-space: nowrap;
}

.req-chips svg {
  color: var(--cyan);
}

/* Right column */
.download__right {
  display: flex;
  flex-direction: column;
  gap: 14px;
  min-width: 0;
}

.install {
  padding: 18px 18px 8px;
  border-radius: 20px;
  border: 1px solid rgba(130, 146, 255, 0.16);
  background: rgba(255, 255, 255, 0.03);
}

.install__head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  padding-bottom: 13px;
  border-bottom: 1px solid rgba(130, 146, 255, 0.12);
  font-size: 9.5px;
  font-weight: 600;
  letter-spacing: 0.09em;
  color: var(--cyan);
}

.install__head > span:first-child {
  display: inline-flex;
  align-items: center;
  gap: 7px;
}

.install__os {
  padding: 3px 7px;
  border-radius: 5px;
  border: 1px solid rgba(255, 200, 87, 0.28);
  background: rgba(255, 200, 87, 0.08);
  color: #ffd991;
  font-size: 8px;
  letter-spacing: 0.06em;
}

.install__steps {
  display: flex;
  flex-direction: column;
}

.install__steps li {
  display: flex;
  gap: 12px;
  padding: 13px 0;
}

.install__steps li + li {
  border-top: 1px solid rgba(130, 146, 255, 0.1);
}

.install__num {
  flex: none;
  width: 26px;
  height: 26px;
  display: grid;
  place-items: center;
  border-radius: 9px;
  border: 1px solid rgba(130, 146, 255, 0.22);
  background: rgba(130, 146, 255, 0.08);
  color: #dfe6ff;
  font-size: 11px;
  font-weight: 600;
  margin-top: 1px;
}

.install__steps b {
  display: block;
  font-size: 14px;
  font-weight: 600;
  letter-spacing: -0.01em;
}

.install__steps p {
  margin-top: 3px;
  color: var(--muted);
  font-size: 12.5px;
  line-height: 1.55;
}

.verified {
  padding: 16px 18px 15px;
  border-radius: 20px;
  border: 1px solid rgba(66, 245, 230, 0.17);
  background: rgba(66, 245, 230, 0.035);
}

.verified h3 {
  font-size: 9.5px;
  font-weight: 600;
  letter-spacing: 0.1em;
  color: var(--cyan);
  margin-bottom: 10px;
}

.verified li {
  display: flex;
  align-items: flex-start;
  gap: 8px;
  color: #c3cde9;
  font-size: 12.5px;
  line-height: 1.5;
  padding: 3px 0;
}

.verified li svg {
  flex: none;
  margin-top: 2px;
  color: var(--cyan);
}

.download__preview {
  border-radius: 18px;
  overflow: hidden;
  border: 1px solid rgba(130, 146, 255, 0.15);
  background: #060714;
}

.download__preview img {
  width: 100%;
  height: auto;
  aspect-ratio: 20 / 9;
  object-fit: cover;
}

.download__preview figcaption {
  padding: 9px 12px 10px;
  border-top: 1px solid rgba(130, 146, 255, 0.12);
  font-size: 8.5px;
  letter-spacing: 0.07em;
  color: var(--faint);
  line-height: 1.5;
}

.download__foot {
  margin-top: 18px;
  color: var(--faint);
  font-size: 11.5px;
  line-height: 1.6;
  text-align: center;
  padding: 0 8px;
}

.download__foot .mono {
  color: var(--muted);
  font-size: 11px;
}

.download__foot-link {
  color: var(--cyan) !important;
  white-space: nowrap;
}

.download__foot-link:hover {
  text-decoration: underline;
}

.install__steps p .mono {
  color: #d6def6;
  font-size: 11.5px;
}

@media (max-width: 980px) {
  .download__panel {
    grid-template-columns: 1fr;
    gap: 30px;
    padding: 30px 24px 26px;
  }
  .download__preview {
    display: none;
  }
}

@media (max-width: 640px) {
  .download {
    padding-bottom: 66px;
  }
  .download__panel {
    padding: 24px 17px 20px;
    border-radius: 24px;
  }
  .download__primary,
  .download__alt {
    align-items: stretch;
    width: 100%;
  }
  .download__alt {
    gap: 8px;
  }
  .hashbox__value {
    font-size: 10.5px;
  }
  .req-chips span {
    font-size: 10.5px;
  }
  .install {
    padding: 15px 14px 5px;
  }
  .verified {
    padding: 14px 14px 12px;
  }
}
</style>
