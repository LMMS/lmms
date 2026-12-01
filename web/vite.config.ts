import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";
import tailwindcss from "@tailwindcss/vite";

export default defineConfig({
  base: "/lmms/",
  plugins: [react(), tailwindcss()],
  publicDir: "public",
  build: { outDir: "dist", emptyOutDir: true, sourcemap: true }
});