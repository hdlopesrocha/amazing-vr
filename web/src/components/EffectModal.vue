<script setup>
import { nextTick, ref, watch } from 'vue';
import { ArrowLeft, ArrowRight, BookOpen, Layers, Sparkles, X } from 'lucide-vue-next';
import { asset } from '../utils/asset';

const props = defineProps({
  effect: { type: Object, default: null },
  position: { type: Number, default: 0 },
  total: { type: Number, default: 0 },
});

defineEmits(['close', 'prev', 'next']);

const closeBtn = ref(null);

watch(
  () => props.effect,
  async (value) => {
    if (value) {
      await nextTick();
      closeBtn.value?.focus({ preventScroll: true });
    }
  }
);
</script>

<template>
  <Teleport to="body">
    <Transition name="modal">
      <div
        v-if="effect"
        class="modal"
        role="presentation"
        @click.self="$emit('close')"
      >
        <div
          class="modal__panel"
          role="dialog"
          aria-modal="true"
          aria-labelledby="fx-modal-title"
          :style="{ '--accent': effect.accent }"
        >
          <button
            ref="closeBtn"
            type="button"
            class="icon-button modal__close"
            aria-label="Close effect details"
            @click="$emit('close')"
          >
            <X :size="19" />
          </button>

          <div class="modal__media">
            <Transition name="modal-img" mode="out-in">
              <img
                :key="effect.id"
                :src="asset(effect.image)"
                :alt="`${effect.name} — ${effect.kicker}`"
                width="2400"
                height="1080"
              />
            </Transition>
            <div class="modal__media-shade"></div>
            <div class="modal__media-top">
              <span class="modal__code mono">{{ effect.code }}</span>
              <span class="modal__group mono">{{ effect.group === 'core' ? 'CORE COLLECTION' : 'CREATIVE FRONTIER' }}</span>
            </div>
            <div class="modal__media-caption">
              <span class="modal__kicker mono">{{ String(effect.id).padStart(2, '0') }} / {{ total }} · {{ effect.kicker }}</span>
              <h2 id="fx-modal-title" class="modal__title">{{ effect.name }}</h2>
            </div>
          </div>

          <div class="modal__content">
            <div class="modal__main">
              <p class="modal__lead">{{ effect.short }}</p>
              <p class="modal__desc">{{ effect.description }}</p>

              <div class="modal__section">
                <h3 class="modal__label mono"><Layers :size="14" /> How it renders</h3>
                <ul class="modal__bullets">
                  <li v-for="point in effect.bullets" :key="point">
                    <Sparkles :size="12" />
                    <span>{{ point }}</span>
                  </li>
                </ul>
              </div>
            </div>

            <aside class="modal__aside">
              <div class="modal__info-card">
                <h3 class="modal__label mono"><BookOpen :size="14" /> Report basis</h3>
                <p>{{ effect.report }}</p>
              </div>

              <div class="modal__info-card">
                <h3 class="modal__label mono">Materials &amp; systems</h3>
                <div class="modal__tags">
                  <span v-for="tag in effect.tags" :key="tag" class="tag">{{ tag }}</span>
                </div>
              </div>

              <div class="modal__info-card modal__info-card--note">
                <p>
                  <strong>In the app:</strong> open the carousel and pick
                  <span class="mono">#{{ String(effect.id).padStart(2, '0') }}</span>. Drag the canvas to look or
                  steer the pointer; sensor motion feeds the same parameters.
                </p>
              </div>
            </aside>
          </div>

          <div class="modal__footer">
            <button type="button" class="btn btn-ghost btn-sm" @click="$emit('prev')">
              <ArrowLeft :size="15" /> Previous
            </button>
            <span class="modal__position mono">{{ String(position).padStart(2, '0') }} / {{ total }}</span>
            <button type="button" class="btn btn-ghost btn-sm" @click="$emit('next')">
              Next <ArrowRight :size="15" />
            </button>
          </div>
        </div>
      </div>
    </Transition>
  </Teleport>
</template>

<style scoped>
.modal {
  position: fixed;
  inset: 0;
  z-index: 200;
  display: flex;
  align-items: center;
  justify-content: center;
  padding: 28px 16px;
  background: rgba(3, 4, 12, 0.78);
  backdrop-filter: blur(14px);
  -webkit-backdrop-filter: blur(14px);
  overflow-y: auto;
}

.modal__panel {
  position: relative;
  width: min(1000px, 100%);
  max-height: calc(100vh - 56px);
  overflow-y: auto;
  border-radius: 28px;
  background: linear-gradient(160deg, rgba(19, 24, 54, 0.98), rgba(8, 11, 26, 0.99));
  border: 1px solid rgba(146, 164, 255, 0.24);
  box-shadow:
    0 50px 120px rgba(0, 0, 0, 0.65),
    0 0 120px color-mix(in srgb, var(--accent) 16%, transparent);
  scrollbar-width: thin;
}

.modal__close {
  position: absolute;
  top: 14px;
  right: 14px;
  z-index: 5;
  background: rgba(5, 8, 20, 0.68);
  backdrop-filter: blur(10px);
}

.modal__media {
  position: relative;
  aspect-ratio: 20 / 7.6;
  overflow: hidden;
  background: #050611;
  border-radius: 28px 28px 0 0;
}

.modal__media img {
  width: 100%;
  height: 100%;
  object-fit: cover;
}

.modal__media-shade {
  position: absolute;
  inset: 0;
  background:
    linear-gradient(180deg, rgba(4, 6, 16, 0.42) 0%, transparent 28%, transparent 46%, rgba(8, 11, 26, 0.98) 100%),
    linear-gradient(90deg, rgba(8, 11, 26, 0.55) 0%, transparent 55%);
}

.modal__media-top {
  position: absolute;
  top: 18px;
  left: 22px;
  display: flex;
  gap: 8px;
  align-items: center;
}

.modal__code,
.modal__group {
  padding: 5px 10px;
  border-radius: 999px;
  font-size: 10px;
  font-weight: 600;
  letter-spacing: 0.1em;
}

.modal__code {
  color: #06131a;
  background: var(--accent);
}

.modal__group {
  color: #dbe3ff;
  border: 1px solid rgba(255, 255, 255, 0.16);
  background: rgba(5, 8, 20, 0.55);
  backdrop-filter: blur(10px);
}

.modal__media-caption {
  position: absolute;
  left: 26px;
  right: 26px;
  bottom: 16px;
}

.modal__kicker {
  display: block;
  font-size: 10.5px;
  font-weight: 600;
  letter-spacing: 0.13em;
  text-transform: uppercase;
  color: color-mix(in srgb, var(--accent) 82%, white);
  margin-bottom: 6px;
}

.modal__title {
  font-size: clamp(30px, 4.2vw, 46px);
  line-height: 1;
  letter-spacing: -0.04em;
  font-weight: 650;
}

.modal__content {
  display: grid;
  grid-template-columns: minmax(0, 1.45fr) minmax(0, 0.85fr);
  gap: 30px;
  padding: 26px 28px 10px;
}

.modal__lead {
  font-size: 18px;
  line-height: 1.5;
  color: var(--text);
  font-weight: 500;
  letter-spacing: -0.012em;
}

.modal__desc {
  margin-top: 14px;
  color: var(--muted);
  font-size: 14.5px;
  line-height: 1.7;
}

.modal__section {
  margin-top: 24px;
}

.modal__label {
  display: flex;
  align-items: center;
  gap: 7px;
  font-size: 10.5px;
  font-weight: 600;
  letter-spacing: 0.13em;
  text-transform: uppercase;
  color: var(--faint);
  margin-bottom: 12px;
}

.modal__label svg {
  color: var(--accent);
}

.modal__bullets {
  display: flex;
  flex-direction: column;
  gap: 9px;
}

.modal__bullets li {
  display: flex;
  align-items: flex-start;
  gap: 10px;
  color: #cdd6f2;
  font-size: 14px;
  line-height: 1.55;
}

.modal__bullets svg {
  flex: none;
  margin-top: 4px;
  color: var(--accent);
}

.modal__aside {
  display: flex;
  flex-direction: column;
  gap: 12px;
}

.modal__info-card {
  padding: 15px 16px;
  border-radius: 16px;
  border: 1px solid rgba(130, 146, 255, 0.16);
  background: rgba(255, 255, 255, 0.032);
  font-size: 13px;
  line-height: 1.6;
  color: #c0cbea;
}

.modal__info-card .modal__label {
  margin-bottom: 8px;
}

.modal__info-card--note {
  background: color-mix(in srgb, var(--accent) 8%, rgba(255, 255, 255, 0.02));
  border-color: color-mix(in srgb, var(--accent) 24%, transparent);
}

.modal__info-card--note strong {
  color: var(--text);
}

.modal__info-card--note .mono {
  color: var(--accent);
  font-size: 12px;
}

.modal__tags {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
}

.modal__footer {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  padding: 16px 28px 22px;
}

.modal__position {
  font-size: 11px;
  letter-spacing: 0.08em;
  color: var(--faint);
}

/* Transitions */
.modal-enter-active,
.modal-leave-active {
  transition: opacity 0.25s ease;
}

.modal-enter-active .modal__panel,
.modal-leave-active .modal__panel {
  transition: transform 0.35s var(--ease-out), opacity 0.3s ease;
}

.modal-enter-from,
.modal-leave-to {
  opacity: 0;
}

.modal-enter-from .modal__panel,
.modal-leave-to .modal__panel {
  opacity: 0;
  transform: translateY(18px) scale(0.975);
}

.modal-img-enter-active,
.modal-img-leave-active {
  transition: opacity 0.25s ease, transform 0.4s var(--ease-out);
}

.modal-img-enter-from {
  opacity: 0;
  transform: scale(1.03);
}

.modal-img-leave-to {
  opacity: 0;
}

@media (max-width: 820px) {
  .modal {
    padding: 12px;
    align-items: flex-start;
  }
  .modal__panel {
    max-height: calc(100vh - 24px);
    border-radius: 22px;
  }
  .modal__media {
    aspect-ratio: 16 / 9;
    border-radius: 22px 22px 0 0;
  }
  .modal__content {
    grid-template-columns: 1fr;
    gap: 22px;
    padding: 20px 18px 6px;
  }
  .modal__media-caption {
    left: 18px;
    right: 18px;
    bottom: 12px;
  }
  .modal__media-top {
    left: 16px;
    top: 14px;
  }
  .modal__group {
    display: none;
  }
  .modal__footer {
    padding: 12px 18px 18px;
  }
}
</style>
