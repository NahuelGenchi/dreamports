// Sends a game's root page (/play/<game>/) on to its compiled version's folder (e.g. c/), keeping ?proof and #hash.
(() => {
  const to = document.currentScript?.dataset.to;
  if (to && /^[a-z0-9-]+\/$/.test(to)) location.replace(to + location.search + location.hash);
})();
