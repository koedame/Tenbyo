// Not a module, so that it still runs when app.js or kit.js cannot be loaded or throws. app.js sets data-ready on <html> when it has started.
addEventListener('load', () => {
  if (!document.documentElement.hasAttribute('data-ready')) document.getElementById('broken').hidden = false;
});
