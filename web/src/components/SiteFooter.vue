<script setup>
import { ArrowUp, Download, FileArchive, FileText, ShieldCheck } from 'lucide-vue-next';
import LotusMark from './LotusMark.vue';

const props = defineProps({
  release: { type: Object, required: true },
});

const year = new Date().getFullYear();
</script>

<template>
  <footer class="footer">
    <div class="container">
      <div class="footer__top">
        <div class="footer__brand">
          <a href="#top" class="footer__logo" aria-label="Microdose Vulkan Lab — back to top">
            <LotusMark :size="40" />
            <span>
              <b class="mono">MICRODOSE</b>
              <small class="mono">// VULKAN LAB</small>
            </span>
          </a>
          <p class="footer__blurb">
            A native Android Vulkan instrument for light, motion and computation. Built from first
            principles as an independent prototype based on the Microdose VR rendering technical report.
          </p>
          <span class="footer__pill mono"><ShieldCheck :size="13" /> v{{ release.version }} · signed release · 0 permissions</span>
        </div>

        <nav class="footer__cols" aria-label="Footer">
          <div class="footer__col">
            <h4 class="mono">EXPLORE</h4>
            <a href="#effects">17 effects</a>
            <a href="#sensors">Sensors &amp; motion</a>
            <a href="#outputs">Output modes</a>
            <a href="#architecture">Architecture</a>
            <a href="#download">Download</a>
          </div>
          <div class="footer__col">
            <h4 class="mono">RELEASE · GITHUB</h4>
            <a :href="release.apk.url" :download="release.apk.file" target="_blank" rel="noopener">
              <Download :size="13" /> {{ release.apk.file }} · {{ release.apk.sizeLabel }}
            </a>
            <a :href="release.apk.latestUrl" :download="release.apk.latestFile" target="_blank" rel="noopener">
              <Download :size="13" /> {{ release.apk.latestFile }} · latest alias
            </a>
            <a :href="release.aab.url" :download="release.aab.file" target="_blank" rel="noopener">
              <FileArchive :size="13" /> {{ release.aab.file }}
            </a>
            <a :href="release.checksumsUrl" target="_blank" rel="noopener">
              <ShieldCheck :size="13" /> SHA256SUMS
            </a>
            <a :href="release.releaseUrl" target="_blank" rel="noopener">
              <FileText :size="13" /> Release notes &amp; assets
            </a>
          </div>
          <div class="footer__col">
            <h4 class="mono">BUILD</h4>
            <span>Version {{ release.version }} · code {{ release.versionCode }}</span>
            <span>Vulkan 1.1 · C++20 · GLSL 450</span>
            <span>arm64-v8a + x86_64</span>
            <span>Android {{ release.minSdk >= 28 ? '9+' : release.minSdk }}+ · target API {{ release.targetSdk }}</span>
            <span>{{ release.apk.sizeLabel }} signed APK</span>
          </div>
        </nav>
      </div>

      <div class="footer__bottom">
        <p>
          Independent research prototype. Not affiliated with Microdose VR. Screenshots are captures of the
          app running on an Android 15 emulator. Creative Frontiers G.1–G.10 are proposed effects from the
          report; Dreamweave is a procedural approximation, not neural output.
        </p>
        <div class="footer__meta">
          <span class="mono">© {{ year }} Microdose Vulkan Lab</span>
          <a href="#top" class="footer__top-link mono">BACK TO TOP <ArrowUp :size="13" /></a>
        </div>
      </div>
    </div>
  </footer>
</template>

<style scoped>
.footer {
  position: relative;
  padding: 58px 0 30px;
  border-top: 1px solid rgba(130, 146, 255, 0.13);
  background: linear-gradient(180deg, rgba(6, 8, 20, 0.35), rgba(4, 5, 14, 0.82));
}

.footer__top {
  display: grid;
  grid-template-columns: minmax(0, 1fr) minmax(0, 1.25fr);
  gap: 48px;
  padding-bottom: 38px;
}

.footer__logo {
  display: inline-flex;
  align-items: center;
  gap: 12px;
  margin-bottom: 16px;
}

.footer__logo > span {
  display: flex;
  flex-direction: column;
  gap: 4px;
  line-height: 1;
}

.footer__logo b {
  font-size: 13px;
  letter-spacing: 0.14em;
  color: var(--text);
}

.footer__logo small {
  font-size: 10px;
  letter-spacing: 0.14em;
  color: var(--cyan);
  font-weight: 600;
}

.footer__blurb {
  max-width: 420px;
  color: var(--muted);
  font-size: 13.5px;
  line-height: 1.65;
}

.footer__pill {
  display: inline-flex;
  align-items: center;
  gap: 7px;
  margin-top: 16px;
  padding: 6px 10px;
  border-radius: 999px;
  border: 1px solid rgba(66, 245, 230, 0.2);
  background: rgba(66, 245, 230, 0.055);
  color: #b9fbf5;
  font-size: 9.5px;
  font-weight: 550;
  letter-spacing: 0.04em;
}

.footer__cols {
  display: grid;
  grid-template-columns: 0.85fr 1fr 1.25fr;
  gap: 26px;
}

.footer__col {
  display: flex;
  flex-direction: column;
  align-items: flex-start;
  gap: 9px;
}

.footer__col h4 {
  font-size: 9.5px;
  font-weight: 600;
  letter-spacing: 0.12em;
  color: var(--faint);
  margin-bottom: 3px;
}

.footer__col a,
.footer__col span {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  color: var(--muted);
  font-size: 12.5px;
  line-height: 1.45;
  transition: color 0.2s;
}

.footer__col a:hover {
  color: var(--cyan);
}

.footer__col svg {
  color: var(--faint);
  flex: none;
}

.footer__bottom {
  display: flex;
  justify-content: space-between;
  align-items: flex-end;
  gap: 30px;
  padding-top: 22px;
  border-top: 1px solid rgba(130, 146, 255, 0.12);
}

.footer__bottom p {
  max-width: 720px;
  color: var(--faint);
  font-size: 11.5px;
  line-height: 1.65;
}

.footer__meta {
  display: flex;
  align-items: center;
  gap: 18px;
  flex: none;
  font-size: 9.5px;
  color: var(--faint);
  white-space: nowrap;
}

.footer__top-link {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  color: var(--muted);
  font-size: 9.5px;
  letter-spacing: 0.06em;
  transition: color 0.2s;
}

.footer__top-link:hover {
  color: var(--cyan);
}

@media (max-width: 980px) {
  .footer__top {
    grid-template-columns: 1fr;
    gap: 30px;
  }
}

@media (max-width: 640px) {
  .footer {
    padding-top: 44px;
  }
  .footer__cols {
    grid-template-columns: 1fr 1fr;
    gap: 24px;
  }
  .footer__col:last-child {
    grid-column: 1 / -1;
  }
  .footer__bottom {
    flex-direction: column;
    align-items: flex-start;
    gap: 18px;
  }
  .footer__meta {
    flex-wrap: wrap;
    white-space: normal;
    gap: 12px 18px;
  }
}
</style>
