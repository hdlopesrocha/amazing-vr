<script setup>
import { outputs, postModules } from '../data/effects';
import { asset } from '../utils/asset';
</script>

<template>
  <section id="outputs" class="section outputs">
    <div class="container">
      <div class="section-head section-head--center" v-reveal>
        <span class="eyebrow eyebrow--violet">Camera, projection &amp; post</span>
        <h2 class="section-title">One scene. <em>Four ways to see it.</em></h2>
        <p class="section-lead" style="margin-inline: auto">
          Every effect renders through the same pipeline and can leave as a flat VJ view, a stereo
          headset image, a 360° equirectangular panorama or a circular fulldome master — then run through
          the post-process chain.
        </p>
      </div>

      <div class="outputs__grid">
        <article
          v-for="(mode, i) in outputs"
          :key="mode.id"
          class="out-card glass"
          :style="{ '--accent': mode.accent }"
          v-reveal="i * 70"
        >
          <div class="out-card__media">
            <img :src="asset(mode.image)" :alt="`${mode.name} output mode`" width="1600" height="720" loading="lazy" decoding="async" />
            <div class="out-card__shade"></div>
            <div class="out-card__badges">
              <span class="out-card__code mono">{{ mode.code }}</span>
              <span class="out-card__tag">{{ mode.tag }}</span>
            </div>
          </div>
          <div class="out-card__body">
            <h3 class="out-card__name">{{ mode.name }}</h3>
            <p class="out-card__desc">{{ mode.description }}</p>
            <div class="out-card__specs">
              <span v-for="spec in mode.specs" :key="spec" class="mono">{{ spec }}</span>
            </div>
          </div>
        </article>
      </div>

      <div class="post glass" v-reveal="80">
        <div class="post__head">
          <div>
            <span class="eyebrow eyebrow--gold">Post-process chain</span>
            <h3 class="post__title">Six modules between pixels and final light.</h3>
          </div>
          <p class="post__note">
            Bloom is a real two-level Gaussian chain. Exposure, Depth, LUT, Fader and Mirror follow as
            tunable stages. The in-app drawer toggles every module live.
          </p>
        </div>

        <div class="post__grid">
          <div v-for="(m, i) in postModules" :key="m.name" class="post-mod" :style="{ '--accent': m.accent }">
            <div class="post-mod__top">
              <span class="post-mod__dot"></span>
              <span class="post-mod__num mono">0{{ i + 1 }}</span>
              <h4 class="post-mod__name">{{ m.name }}</h4>
            </div>
            <p class="post-mod__detail">{{ m.detail }}</p>
          </div>
        </div>
      </div>
    </div>
  </section>
</template>

<style scoped>
.outputs__grid {
  display: grid;
  grid-template-columns: repeat(2, minmax(0, 1fr));
  gap: 22px;
}

.out-card {
  position: relative;
  overflow: hidden;
  border-radius: 24px;
  background: linear-gradient(170deg, rgba(18, 23, 50, 0.76), rgba(9, 12, 28, 0.9));
  transition: transform 0.35s var(--ease-out), border-color 0.3s, box-shadow 0.35s;
}

.out-card:hover {
  transform: translateY(-5px);
  border-color: color-mix(in srgb, var(--accent) 42%, transparent);
  box-shadow: 0 26px 60px rgba(0, 0, 0, 0.45), 0 0 50px color-mix(in srgb, var(--accent) 12%, transparent);
}

.out-card__media {
  position: relative;
  aspect-ratio: 20 / 9;
  overflow: hidden;
  background: #050611;
}

.out-card__media img {
  width: 100%;
  height: 100%;
  object-fit: cover;
  transition: transform 0.8s var(--ease-out);
}

.out-card:hover .out-card__media img {
  transform: scale(1.04);
}

.out-card__shade {
  position: absolute;
  inset: 0;
  background: linear-gradient(180deg, rgba(4, 6, 16, 0.36) 0%, transparent 30%, transparent 65%, rgba(9, 12, 28, 0.9) 100%);
  pointer-events: none;
}

.out-card__badges {
  position: absolute;
  top: 14px;
  left: 14px;
  right: 14px;
  display: flex;
  justify-content: space-between;
  gap: 8px;
}

.out-card__code,
.out-card__tag {
  padding: 5px 10px;
  border-radius: 999px;
  background: rgba(5, 8, 20, 0.62);
  border: 1px solid rgba(255, 255, 255, 0.14);
  backdrop-filter: blur(10px);
  font-size: 9.5px;
  font-weight: 600;
  letter-spacing: 0.08em;
}

.out-card__code {
  color: color-mix(in srgb, var(--accent) 82%, white);
  border-color: color-mix(in srgb, var(--accent) 35%, transparent);
}

.out-card__tag {
  color: #dbe3ff;
  font-family: var(--font-mono);
}

.out-card__body {
  padding: 20px 22px 22px;
}

.out-card__name {
  font-size: 25px;
  font-weight: 630;
  line-height: 1.1;
  letter-spacing: -0.03em;
}

.out-card__desc {
  margin-top: 10px;
  color: var(--muted);
  font-size: 14px;
  line-height: 1.65;
}

.out-card__specs {
  display: flex;
  flex-wrap: wrap;
  gap: 7px;
  margin-top: 16px;
}

.out-card__specs span {
  padding: 5px 9px;
  border-radius: 8px;
  border: 1px solid rgba(130, 146, 255, 0.16);
  background: rgba(255, 255, 255, 0.035);
  font-size: 10px;
  color: #b9c4e6;
  letter-spacing: 0.015em;
}

/* Post-process chain */
.post {
  margin-top: 24px;
  border-radius: 24px;
  padding: 26px 26px 24px;
  background: linear-gradient(160deg, rgba(18, 23, 50, 0.66), rgba(8, 11, 26, 0.8));
}

.post__head {
  display: flex;
  align-items: flex-end;
  justify-content: space-between;
  gap: 30px;
  margin-bottom: 22px;
}

.post__title {
  margin-top: 10px;
  font-size: clamp(22px, 2.4vw, 30px);
  font-weight: 620;
  letter-spacing: -0.03em;
  line-height: 1.12;
}

.post__note {
  max-width: 400px;
  color: var(--muted);
  font-size: 13px;
  line-height: 1.6;
}

.post__grid {
  display: grid;
  grid-template-columns: repeat(6, minmax(0, 1fr));
  gap: 10px;
}

.post-mod {
  padding: 14px 13px 13px;
  border-radius: 15px;
  border: 1px solid rgba(130, 146, 255, 0.14);
  background: rgba(255, 255, 255, 0.028);
  transition: border-color 0.25s, background 0.25s, transform 0.25s var(--ease-out);
}

.post-mod:hover {
  transform: translateY(-3px);
  border-color: color-mix(in srgb, var(--accent) 42%, transparent);
  background: color-mix(in srgb, var(--accent) 7%, rgba(255, 255, 255, 0.02));
}

.post-mod__top {
  display: flex;
  align-items: center;
  gap: 6px;
  margin-bottom: 8px;
}

.post-mod__dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: var(--accent);
  box-shadow: 0 0 8px var(--accent);
  flex: none;
}

.post-mod__num {
  font-size: 9.5px;
  color: var(--faint);
}

.post-mod__name {
  font-size: 14.5px;
  font-weight: 620;
  letter-spacing: -0.015em;
  margin-left: 2px;
}

.post-mod__detail {
  color: var(--muted);
  font-size: 11.5px;
  line-height: 1.5;
}

@media (max-width: 1080px) {
  .post__grid {
    grid-template-columns: repeat(3, minmax(0, 1fr));
  }
  .post__head {
    flex-direction: column;
    align-items: flex-start;
    gap: 12px;
  }
}

@media (max-width: 820px) {
  .outputs__grid {
    grid-template-columns: 1fr;
  }
}

@media (max-width: 600px) {
  .post {
    padding: 20px 16px 18px;
  }
  .post__grid {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
  .out-card__body {
    padding: 16px 16px 18px;
  }
  .out-card__name {
    font-size: 22px;
  }
  .out-card__desc {
    font-size: 13.5px;
  }
}
</style>
