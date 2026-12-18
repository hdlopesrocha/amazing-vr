<script setup>
import { useId } from 'vue';

defineProps({
  size: { type: Number, default: 36 },
  glow: { type: Boolean, default: true },
});

const uid = useId().replace(/[^a-zA-Z0-9]/g, '');
const gradId = `lotus-grad-${uid}`;
</script>

<template>
  <svg
    :width="size"
    :height="size"
    viewBox="0 0 64 64"
    fill="none"
    xmlns="http://www.w3.org/2000/svg"
    aria-hidden="true"
    class="lotus-mark"
    :class="{ 'lotus-mark--glow': glow }"
  >
    <defs>
      <linearGradient :id="gradId" x1="8" y1="8" x2="56" y2="56" gradientUnits="userSpaceOnUse">
        <stop offset="0" stop-color="#42f5e6" />
        <stop offset="0.52" stop-color="#9b7bff" />
        <stop offset="1" stop-color="#ff5cb8" />
      </linearGradient>
    </defs>
    <rect x="1" y="1" width="62" height="62" rx="17" fill="#080a1b" stroke="rgba(146,164,255,.28)" />
    <g :stroke="`url(#${gradId})`" stroke-width="2.4" stroke-linejoin="round" stroke-linecap="round">
      <path d="M32 9c5 7 6.5 15 0 23-6.5-8-5-16 0-23Z" />
      <path d="M32 9c5 7 6.5 15 0 23-6.5-8-5-16 0-23Z" transform="rotate(60 32 32)" />
      <path d="M32 9c5 7 6.5 15 0 23-6.5-8-5-16 0-23Z" transform="rotate(120 32 32)" />
      <path d="M32 9c5 7 6.5 15 0 23-6.5-8-5-16 0-23Z" transform="rotate(180 32 32)" />
      <path d="M32 9c5 7 6.5 15 0 23-6.5-8-5-16 0-23Z" transform="rotate(240 32 32)" />
      <path d="M32 9c5 7 6.5 15 0 23-6.5-8-5-16 0-23Z" transform="rotate(300 32 32)" />
    </g>
    <circle cx="32" cy="32" r="5.4" fill="#ffc857" />
    <circle cx="32" cy="32" r="2.1" fill="#080a1b" />
  </svg>
</template>

<style scoped>
.lotus-mark {
  display: block;
  flex: none;
}

.lotus-mark--glow {
  filter: drop-shadow(0 0 14px rgba(66, 245, 230, 0.22));
}
</style>
