const menu = document.getElementById("states");

export async function setupStates(request, build, busy, restored, message) {
  try {
    // Only these builds have been checked against the original snapshot layout.
    if (build === "248-162-180-118-93-43-51-113-242-199-124-242" ||
        build === "4-133-234-199-138-168-15-190-144-31-75-192" ||
        build === "125-7-255-80-196-242-201-124-140-247-164-196" ||
        build === "199-41-199-40-42-109-77-192-194-32-129-112" ||
        build === "192-25-164-91-65-21-235-94-114-175-84-233" ||
        build === "197-48-136-177-177-22-116-255-143-124-183-199") {
      build = "51-132-150-112-47-120-84-148-108-188-136-35";
    }
    const cache = await caches.open("spectrobes-states-v1-" + build);
    for (let slot = 1; slot <= 3; slot++) {
      const key = new URL("./state-" + slot, location.href);
      const row = document.createElement("div");
      const label = document.createElement("span");
      const save = document.createElement("button");
      const load = document.createElement("button");
      load.textContent = "Load";
      function update(date) {
        label.textContent = "Slot " + slot + " · " + (date ? new Date(date).toLocaleString() : "Empty");
        save.textContent = date ? "Replace" : "Save";
        load.disabled = !date;
      }
      update((await cache.match(key))?.headers.get("saved"));
      row.append(label, save, load);
      menu.querySelector("fieldset").append(row);

      async function run(writing) {
        if (writing && !load.disabled && !confirm("Replace slot " + slot + "?")) return;
        const controls = menu.querySelector("fieldset");
        controls.disabled = true;
        busy(true);
        message(writing ? "Saving state…" : "Loading state…");
        try {
          if (writing) {
            const date = new Date().toISOString();
            const {blob} = await request("snapshot");
            const stream = blob.stream().pipeThrough(new CompressionStream("gzip"));
            await cache.put(key, new Response(stream, {headers:{saved:date}}));
            update(date);
          } else {
            const state = await cache.match(key);
            if (!state) {
              update(null);
              throw Error("This slot is empty.");
            }
            // Finish decompression and validate before touching the live machine.
            const stream = state.body.pipeThrough(new DecompressionStream("gzip"));
            const data = await new Response(stream).arrayBuffer();
            const {output} = await request("restore", {state:data}, [data]);
            restored(output);
          }
          message((writing ? "Saved to" : "Loaded") + " slot " + slot + ".");
        } catch (error) {
          message("Savestate failed. " + error.message);
        } finally {
          controls.disabled = false;
          busy(false);
        }
      }
      save.onclick = () => run(true);
      load.onclick = () => run(false);
    }
    menu.hidden = false;
  } catch (error) {
    message("Savestate storage unavailable. " + error.message);
  }
}
