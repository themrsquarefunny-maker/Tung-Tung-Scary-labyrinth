import type { CapacitorConfig } from "@capacitor/cli";

const config: CapacitorConfig = {
  appId: "com.tungtung.scarylabyrinth",
  appName: "Tung Tung Scary Labyrinth",
  webDir: "dist",
  bundledWebRuntime: false,
  android: {
    allowMixedContent: true,
    backgroundColor: "#000000",
  },
};

export default config;
