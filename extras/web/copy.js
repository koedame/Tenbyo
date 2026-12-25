// The buttons that copy a block of code. When the browser refuses, the code is selected so that Ctrl+C is all that is left to do.
export function bindCopy(button, source, text, { clipboard, select, wait }) {
  const label = button.textContent;
  button.onclick = async () => {
    try { await clipboard().writeText(source.textContent); button.textContent = text.copied; }
    catch { select(source); button.textContent = text.selected; }
    wait(() => { button.textContent = label; }, 2000);
  };
}
