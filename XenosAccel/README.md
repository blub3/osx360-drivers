# XenosAccel

The accelerator that OpenGL finds for the display, step 4.1b (second part) of `docs/gpu-driver-plan.md`. Loaded by hand, never at boot; it does not touch the GPU.

- Off by default: without the personality key `XenosAccelPublish` it changes nothing.
- With it, `XenonFramebufferTest` gets `IOAccelTypes` and `IOAccelIndex`, and the service gets `IOGLBundleName`: `GLDriverXenosNone` (no such bundle), or `GLDriverXenosLog` with `XenosAccelLogGLD` too. Unloading takes exactly these away.
- It sets no `AccelCaps` and gives out no user clients.
- While it is published, every program started after that which uses OpenGL finds the GLD. Screen saver off, unload after each test.

```sh
tools/host/gpu-dev.sh XenosAccel build --strict
tools/host/gpu-dev.sh XenosAccel load --key XenosAccelPublish --wait 2   # on the owner's OK
```

`tools/gpu/accel-probe.c` shows what is published (read-only).
