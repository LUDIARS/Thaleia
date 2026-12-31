import { configDefaults, defineConfig } from 'vitest/config';

export default defineConfig({
  test: {
    // The libraries under lib/ own their tests, including suites using node:test.
    // Keep Vitest's defaults and all of Thaleia's existing test discovery.
    exclude: [...configDefaults.exclude, 'lib/**'],
  },
});
