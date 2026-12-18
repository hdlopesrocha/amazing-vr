// v-reveal or v-reveal="120" — fades / lifts an element in the first time it enters the viewport.
export const reveal = {
  mounted(el, binding) {
    const reduced = window.matchMedia?.('(prefers-reduced-motion: reduce)')?.matches;
    el.classList.add('reveal');
    const delay = Number(binding.value) || 0;
    if (delay) el.style.setProperty('--reveal-delay', `${delay}ms`);
    if (reduced || !('IntersectionObserver' in window)) {
      el.classList.add('is-visible');
      return;
    }
    const observer = new IntersectionObserver(
      (entries) => {
        for (const entry of entries) {
          if (entry.isIntersecting) {
            el.classList.add('is-visible');
            observer.unobserve(el);
          }
        }
      },
      { threshold: 0.12, rootMargin: '0px 0px -6% 0px' }
    );
    observer.observe(el);
    el._revealObserver = observer;
  },
  unmounted(el) {
    el._revealObserver?.disconnect();
  },
};
