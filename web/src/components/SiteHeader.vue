<script setup>
import { onBeforeUnmount, onMounted, ref, watch } from 'vue';
import { Download, Menu, X } from 'lucide-vue-next';
import LotusMark from './LotusMark.vue';

const props = defineProps({
  release: { type: Object, required: true },
});

const links = [
  { id: 'effects', label: 'Effects' },
  { id: 'sensors', label: 'Sensors' },
  { id: 'outputs', label: 'Outputs' },
  { id: 'architecture', label: 'Architecture' },
  { id: 'download', label: 'Download' },
];

const scrolled = ref(false);
const menuOpen = ref(false);
const active = ref('top');
let observer;
let sectionEls = [];

function onScroll() {
  scrolled.value = window.scrollY > 18;
}

function closeMenu() {
  menuOpen.value = false;
}

watch(menuOpen, (open) => {
  document.body.classList.toggle('no-scroll', open);
});

function onKeydown(e) {
  if (e.key === 'Escape') closeMenu();
}

function onResize() {
  if (window.innerWidth > 980) closeMenu();
}

onMounted(() => {
  onScroll();
  window.addEventListener('scroll', onScroll, { passive: true });
  window.addEventListener('keydown', onKeydown);
  window.addEventListener('resize', onResize);

  sectionEls = ['top', ...links.map((l) => l.id)]
    .map((id) => document.getElementById(id))
    .filter(Boolean);
  if ('IntersectionObserver' in window) {
    observer = new IntersectionObserver(
      (entries) => {
        for (const entry of entries) {
          if (entry.isIntersecting) active.value = entry.target.id;
        }
      },
      { rootMargin: '-35% 0px -55% 0px', threshold: 0 }
    );
    sectionEls.forEach((el) => observer.observe(el));
  }
});

onBeforeUnmount(() => {
  window.removeEventListener('scroll', onScroll);
  window.removeEventListener('keydown', onKeydown);
  window.removeEventListener('resize', onResize);
  observer?.disconnect();
  document.body.classList.remove('no-scroll');
});
</script>

<template>
  <header class="header" :class="{ 'is-scrolled': scrolled, 'is-open': menuOpen }">
    <div class="container header__inner">
      <a href="#top" class="brand" aria-label="Microdose Vulkan Lab — back to top" @click="closeMenu">
        <LotusMark :size="38" />
        <span class="brand__text">
          <span class="brand__name">MICRODOSE</span>
          <span class="brand__sub"><i>//</i> VULKAN LAB</span>
        </span>
      </a>

      <nav class="nav" aria-label="Primary">
        <a
          v-for="link in links"
          :key="link.id"
          :href="`#${link.id}`"
          class="nav__link"
          :class="{ 'is-active': active === link.id }"
        >
          {{ link.label }}
        </a>
      </nav>

      <div class="header__actions">
        <span class="version-chip mono">v{{ release.version }}</span>
        <a
          class="btn btn-primary btn-sm header__download"
          :href="release.apk.latestUrl"
          :download="release.apk.latestFile"
          target="_blank"
          rel="noopener"
        >
          <Download :size="15" :stroke-width="2.4" />
          <span>Download APK</span>
        </a>
        <button
          class="icon-button mobile-toggle"
          type="button"
          :aria-expanded="menuOpen"
          aria-controls="mobile-nav"
          :aria-label="menuOpen ? 'Close menu' : 'Open menu'"
          @click="menuOpen = !menuOpen"
        >
          <X v-if="menuOpen" :size="19" />
          <Menu v-else :size="19" />
        </button>
      </div>
    </div>

    <Transition name="menu">
      <div v-if="menuOpen" id="mobile-nav" class="mobile-panel">
        <div class="container mobile-panel__inner">
          <nav class="mobile-panel__nav" aria-label="Mobile">
            <a
              v-for="(link, i) in links"
              :key="link.id"
              :href="`#${link.id}`"
              class="mobile-panel__link"
              @click="closeMenu"
            >
              <span class="mono">0{{ i + 1 }}</span>
              {{ link.label }}
            </a>
          </nav>
          <a
            class="btn btn-primary mobile-panel__cta"
            :href="release.apk.latestUrl"
            :download="release.apk.latestFile"
            target="_blank"
            rel="noopener"
            @click="closeMenu"
          >
            <Download :size="17" />
            Download APK · {{ release.apk.kbLabel }}
          </a>
        </div>
      </div>
    </Transition>
  </header>
</template>

<style scoped>
.header {
  position: fixed;
  inset: 0 0 auto 0;
  z-index: 60;
  transition: background 0.35s, border-color 0.35s, backdrop-filter 0.35s;
  border-bottom: 1px solid transparent;
}

.header.is-scrolled {
  background: rgba(5, 6, 15, 0.86);
  border-bottom-color: rgba(130, 146, 255, 0.13);
  backdrop-filter: blur(18px) saturate(1.3);
  -webkit-backdrop-filter: blur(18px) saturate(1.3);
}

.header.is-open {
  background: #050711;
  border-bottom-color: rgba(130, 146, 255, 0.18);
  border-radius: 0 0 22px 22px;
  box-shadow: 0 26px 60px rgba(0, 0, 0, 0.55);
}

.header__inner {
  height: 78px;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 20px;
}

.brand {
  display: inline-flex;
  align-items: center;
  gap: 12px;
  flex: none;
}

.brand__text {
  display: flex;
  flex-direction: column;
  line-height: 1;
  gap: 5px;
}

.brand__name {
  font-family: var(--font-mono);
  font-size: 13.5px;
  font-weight: 700;
  letter-spacing: 0.13em;
  color: var(--text);
}

.brand__sub {
  font-family: var(--font-mono);
  font-size: 10.5px;
  font-weight: 600;
  letter-spacing: 0.13em;
  color: var(--cyan);
}

.brand__sub i {
  font-style: normal;
  color: var(--faint);
}

.nav {
  display: flex;
  align-items: center;
  gap: 4px;
  padding: 5px;
  border-radius: 999px;
  border: 1px solid rgba(130, 146, 255, 0.14);
  background: rgba(12, 15, 34, 0.55);
  backdrop-filter: blur(12px);
}

.nav__link {
  position: relative;
  padding: 8px 15px;
  border-radius: 999px;
  font-size: 13.5px;
  font-weight: 500;
  color: var(--muted);
  transition: color 0.2s, background 0.2s;
}

.nav__link:hover {
  color: var(--text);
}

.nav__link.is-active {
  color: var(--text);
  background: rgba(255, 255, 255, 0.075);
}

.nav__link.is-active::after {
  content: '';
  position: absolute;
  left: 50%;
  bottom: 2px;
  width: 4px;
  height: 4px;
  margin-left: -2px;
  border-radius: 50%;
  background: var(--cyan);
  box-shadow: 0 0 8px var(--cyan);
}

.header__actions {
  display: flex;
  align-items: center;
  gap: 10px;
  flex: none;
}

.version-chip {
  font-size: 10.5px;
  font-weight: 600;
  letter-spacing: 0.06em;
  color: var(--gold);
  padding: 6px 10px;
  border-radius: 999px;
  border: 1px solid rgba(255, 200, 87, 0.28);
  background: rgba(255, 200, 87, 0.07);
  white-space: nowrap;
}

.mobile-toggle {
  display: none;
}

.mobile-panel {
  display: none;
}

@media (max-width: 1080px) {
  .nav__link {
    padding: 8px 11px;
    font-size: 13px;
  }
  .version-chip {
    display: none;
  }
}

@media (max-width: 980px) {
  .nav {
    display: none;
  }
  .mobile-toggle {
    display: inline-grid;
  }
  .mobile-panel {
    display: block;
    padding: 0;
  }
  .mobile-panel__inner {
    display: flex;
    flex-direction: column;
    gap: 16px;
    padding: 6px 0 24px;
    border-top: 1px solid rgba(130, 146, 255, 0.12);
  }
  .mobile-panel__nav {
    display: flex;
    flex-direction: column;
  }
  .mobile-panel__link {
    display: flex;
    align-items: center;
    gap: 14px;
    padding: 13px 4px;
    font-size: 19px;
    font-weight: 550;
    letter-spacing: -0.01em;
    border-bottom: 1px solid rgba(130, 146, 255, 0.1);
  }
  .mobile-panel__link span {
    font-size: 11px;
    color: var(--cyan);
    letter-spacing: 0.08em;
  }
  .mobile-panel__cta {
    align-self: flex-start;
  }
  .menu-enter-active,
  .menu-leave-active {
    transition: opacity 0.22s ease, transform 0.22s ease;
  }
  .menu-enter-from,
  .menu-leave-to {
    opacity: 0;
    transform: translateY(-8px);
  }
}

@media (max-width: 520px) {
  .header__inner {
    height: 68px;
  }
  .brand__sub {
    display: none;
  }
  .header__download span {
    display: none;
  }
  .header__download {
    width: 38px;
    height: 38px;
    padding: 0;
    border-radius: 50%;
  }
}
</style>
