<script setup>
import { computed, onBeforeUnmount, ref } from 'vue';
import { ArrowUpRight, MousePointer2 } from 'lucide-vue-next';
import { effects } from '../data/effects';
import { asset } from '../utils/asset';
import EffectModal from './EffectModal.vue';

const filters = [
  { id: 'all', label: 'All effects', count: effects.length },
  { id: 'core', label: 'Core collection', count: effects.filter((e) => e.group === 'core').length },
  { id: 'frontier', label: 'Creative Frontiers', count: effects.filter((e) => e.group === 'frontier').length },
];

const filter = ref('all');
const selected = ref(null);
let lastFocused = null;

const filtered = computed(() =>
  filter.value === 'all' ? effects : effects.filter((e) => e.group === filter.value)
);

const selectedIndex = computed(() =>
  selected.value ? effects.findIndex((e) => e.id === selected.value.id) : -1
);

function setFilter(id) {
  if (filter.value === id) return;
  filter.value = id;
}

function onKeydown(e) {
  if (!selected.value) return;
  if (e.key === 'Escape') {
    e.preventDefault();
    close();
  } else if (e.key === 'ArrowLeft') {
    e.preventDefault();
    step(-1);
  } else if (e.key === 'ArrowRight') {
    e.preventDefault();
    step(1);
  }
}

function open(effect) {
  lastFocused = document.activeElement instanceof HTMLElement ? document.activeElement : null;
  selected.value = effect;
  document.body.classList.add('no-scroll');
  window.addEventListener('keydown', onKeydown);
}

function close() {
  selected.value = null;
  document.body.classList.remove('no-scroll');
  window.removeEventListener('keydown', onKeydown);
  lastFocused?.focus?.({ preventScroll: true });
}

function step(direction) {
  if (selectedIndex.value < 0) return;
  const next = (selectedIndex.value + direction + effects.length) % effects.length;
  selected.value = effects[next];
}

onBeforeUnmount(() => {
  window.removeEventListener('keydown', onKeydown);
  document.body.classList.remove('no-scroll');
});
</script>

<template>
  <section id="effects" class="section effects">
    <div class="container">
      <div class="effects__head">
        <div class="section-head" v-reveal>
          <span class="eyebrow">The effect library</span>
          <h2 class="section-title">Seventeen ways to <em>bend light.</em></h2>
          <p class="section-lead">
            Seven core pieces from the report’s confirmed rendering families, plus all ten proposed
            Creative Frontiers — including the Aurora Mycelium capstone. Tap any card for the mechanism,
            the report basis and the systems behind it.
          </p>
        </div>

        <div class="filters glass" role="tablist" aria-label="Filter effects" v-reveal="80">
          <button
            v-for="f in filters"
            :key="f.id"
            type="button"
            role="tab"
            class="filters__btn"
            :class="{ 'is-active': filter === f.id }"
            :aria-selected="filter === f.id"
            @click="setFilter(f.id)"
          >
            {{ f.label }}
            <span class="filters__count mono">{{ f.count }}</span>
          </button>
        </div>
      </div>

      <Transition name="grid-fade" mode="out-in">
        <div :key="filter" class="fx-grid">
          <article
            v-for="(effect, i) in filtered"
            :key="effect.id"
            class="fx-card"
            :style="{ '--accent': effect.accent }"
            role="button"
            tabindex="0"
            :aria-label="`Open details for ${effect.name}`"
            @click="open(effect)"
            @keydown.enter.prevent="open(effect)"
            @keydown.space.prevent="open(effect)"
          >
            <div class="fx-card__media">
              <img
                :src="asset(effect.image)"
                :alt="`${effect.name} — ${effect.kicker}`"
                width="2400"
                height="1080"
                :loading="i < 3 ? 'eager' : 'lazy'"
                decoding="async"
              />
              <span class="fx-card__code mono">{{ effect.code }}</span>
              <span class="fx-card__open" aria-hidden="true"><ArrowUpRight :size="16" /></span>
              <span class="fx-card__fade"></span>
            </div>
            <div class="fx-card__body">
              <div class="fx-card__title-row">
                <span class="fx-card__num mono">{{ String(effect.id).padStart(2, '0') }}</span>
                <h3 class="fx-card__name">{{ effect.name }}</h3>
              </div>
              <p class="fx-card__short">{{ effect.short }}</p>
              <div class="fx-card__tags">
                <span v-for="tag in effect.tags.slice(0, 3)" :key="tag" class="fx-card__tag">{{ tag }}</span>
              </div>
            </div>
          </article>
        </div>
      </Transition>

      <p class="effects__hint mono" v-reveal>
        <MousePointer2 :size="14" />
        Click a card for the mechanism · {{ filtered.length }} shown · {{ effects.length }} total
      </p>
    </div>

    <EffectModal
      :effect="selected"
      :position="selectedIndex + 1"
      :total="effects.length"
      @close="close"
      @prev="step(-1)"
      @next="step(1)"
    />
  </section>
</template>

<style scoped>
.effects {
  padding-top: 96px;
}

.effects__head {
  display: flex;
  align-items: flex-end;
  justify-content: space-between;
  gap: 28px;
  margin-bottom: 36px;
}

.effects__head .section-head {
  margin-bottom: 0;
}

.filters {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  padding: 5px;
  border-radius: 999px;
  flex: none;
  margin-bottom: 4px;
}

.filters__btn {
  display: inline-flex;
  align-items: center;
  gap: 7px;
  padding: 9px 13px;
  border: 0;
  border-radius: 999px;
  background: transparent;
  color: var(--muted);
  font-size: 13px;
  font-weight: 550;
  white-space: nowrap;
  cursor: pointer;
  transition: color 0.2s, background 0.2s;
}

.filters__btn:hover {
  color: var(--text);
}

.filters__btn.is-active {
  color: #041216;
  background: linear-gradient(120deg, #8ef9f1, #42f5e6);
  box-shadow: 0 6px 18px rgba(66, 245, 230, 0.2);
}

.filters__count {
  display: inline-grid;
  place-items: center;
  min-width: 21px;
  height: 19px;
  padding: 0 5px;
  border-radius: 999px;
  background: rgba(255, 255, 255, 0.09);
  font-size: 10px;
  font-weight: 600;
  color: inherit;
}

.filters__btn.is-active .filters__count {
  background: rgba(4, 18, 22, 0.16);
}

.fx-grid {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 20px;
}

.fx-card {
  position: relative;
  display: flex;
  flex-direction: column;
  border-radius: 22px;
  overflow: hidden;
  background: linear-gradient(180deg, rgba(18, 23, 50, 0.76), rgba(10, 13, 30, 0.88));
  border: 1px solid rgba(130, 146, 255, 0.16);
  cursor: pointer;
  transition: transform 0.35s var(--ease-out), border-color 0.3s, box-shadow 0.35s;
  outline-offset: 3px;
}

.fx-card::after {
  content: '';
  position: absolute;
  inset: 0;
  border-radius: inherit;
  pointer-events: none;
  box-shadow: inset 0 0 0 1px color-mix(in srgb, var(--accent) 0%, transparent);
  transition: box-shadow 0.3s;
}

.fx-card:hover,
.fx-card:focus-visible {
  transform: translateY(-6px);
  border-color: color-mix(in srgb, var(--accent) 48%, transparent);
  box-shadow:
    0 26px 60px rgba(0, 0, 0, 0.48),
    0 0 46px color-mix(in srgb, var(--accent) 15%, transparent);
}

.fx-card:hover::after,
.fx-card:focus-visible::after {
  box-shadow: inset 0 0 0 1px color-mix(in srgb, var(--accent) 32%, transparent);
}

.fx-card__media {
  position: relative;
  aspect-ratio: 20 / 9;
  overflow: hidden;
  background: #060714;
}

.fx-card__media img {
  width: 100%;
  height: 100%;
  object-fit: cover;
  transition: transform 0.8s var(--ease-out), filter 0.4s;
}

.fx-card:hover .fx-card__media img,
.fx-card:focus-visible .fx-card__media img {
  transform: scale(1.055);
  filter: saturate(1.08) brightness(1.04);
}

.fx-card__fade {
  position: absolute;
  inset: 0;
  background: linear-gradient(180deg, rgba(4, 6, 16, 0.25) 0%, transparent 30%, transparent 66%, rgba(10, 13, 30, 0.62) 100%);
  pointer-events: none;
}

.fx-card__code {
  position: absolute;
  top: 12px;
  left: 12px;
  z-index: 2;
  padding: 5px 9px;
  border-radius: 999px;
  background: rgba(5, 8, 20, 0.64);
  border: 1px solid color-mix(in srgb, var(--accent) 35%, transparent);
  backdrop-filter: blur(10px);
  color: color-mix(in srgb, var(--accent) 78%, white);
  font-size: 9.5px;
  font-weight: 600;
  letter-spacing: 0.09em;
}

.fx-card__open {
  position: absolute;
  top: 10px;
  right: 10px;
  z-index: 2;
  display: grid;
  place-items: center;
  width: 32px;
  height: 32px;
  border-radius: 50%;
  background: rgba(5, 8, 20, 0.6);
  border: 1px solid rgba(255, 255, 255, 0.16);
  backdrop-filter: blur(10px);
  color: #fff;
  opacity: 0.75;
  transition: background 0.25s, border-color 0.25s, transform 0.25s, opacity 0.25s;
}

.fx-card:hover .fx-card__open,
.fx-card:focus-visible .fx-card__open {
  opacity: 1;
  background: var(--accent);
  border-color: transparent;
  color: #041216;
  transform: rotate(8deg) scale(1.05);
}

.fx-card__body {
  display: flex;
  flex-direction: column;
  gap: 9px;
  padding: 17px 18px 18px;
  flex: 1;
}

.fx-card__title-row {
  display: flex;
  align-items: baseline;
  gap: 10px;
}

.fx-card__num {
  font-size: 11px;
  font-weight: 600;
  letter-spacing: 0.05em;
  color: color-mix(in srgb, var(--accent) 82%, white);
  flex: none;
}

.fx-card__name {
  font-size: 21px;
  line-height: 1.12;
  font-weight: 620;
  letter-spacing: -0.025em;
}

.fx-card__short {
  color: var(--muted);
  font-size: 13.5px;
  line-height: 1.56;
  display: -webkit-box;
  -webkit-line-clamp: 2;
  -webkit-box-orient: vertical;
  overflow: hidden;
}

.fx-card__tags {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
  margin-top: auto;
  padding-top: 5px;
}

.fx-card__tag {
  padding: 3px 8px;
  border-radius: 6px;
  background: rgba(255, 255, 255, 0.045);
  border: 1px solid rgba(130, 146, 255, 0.13);
  font-family: var(--font-mono);
  font-size: 9.5px;
  color: #aeb9dc;
  letter-spacing: 0.01em;
}

.effects__hint {
  display: flex;
  align-items: center;
  justify-content: center;
  gap: 8px;
  margin-top: 28px;
  font-size: 11px;
  letter-spacing: 0.03em;
  color: var(--faint);
  text-align: center;
}

.grid-fade-enter-active,
.grid-fade-leave-active {
  transition: opacity 0.22s ease, transform 0.28s var(--ease-out);
}

.grid-fade-enter-from {
  opacity: 0;
  transform: translateY(10px);
}

.grid-fade-leave-to {
  opacity: 0;
  transform: translateY(-6px);
}

@media (max-width: 1080px) {
  .fx-grid {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
  .effects__head {
    flex-direction: column;
    align-items: flex-start;
    gap: 22px;
  }
}

@media (max-width: 640px) {
  .effects {
    padding-top: 66px;
  }
  .filters {
    width: 100%;
    overflow-x: auto;
    justify-content: flex-start;
    border-radius: 18px;
  }
  .filters__btn {
    flex: 1 0 auto;
    justify-content: center;
    padding: 9px 11px;
    font-size: 12px;
  }
  .fx-grid {
    grid-template-columns: 1fr;
    gap: 16px;
  }
  .fx-card__name {
    font-size: 20px;
  }
}
</style>
