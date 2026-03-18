let modulePromise = null;

async function getModule() {
  if (modulePromise === null) {
    const baseUrl = import.meta.env.BASE_URL || "/";
    const normalizedBase = baseUrl.endsWith("/") ? baseUrl : `${baseUrl}/`;
    const moduleUrl = new URL(`${normalizedBase}wasm/matrix_tools_wasm.js`, window.location.origin).href;
    modulePromise = import(/* @vite-ignore */ moduleUrl).then(async (runtimeModule) =>
      runtimeModule.default()
    );
  }
  return modulePromise;
}

export async function warmupWasmModule() {
  await getModule();
}

export async function invokeStringExport(functionName, args) {
  const Module = await getModule();
  const resultPtr = Module.ccall(
    functionName,
    "number",
    args.map(() => "string"),
    args
  );
  const jsonText = Module.UTF8ToString(resultPtr);
  Module._mt_free_string(resultPtr);
  return JSON.parse(jsonText);
}
