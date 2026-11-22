# Vendored Wayland client declarations

Curfew links against `libwayland-client` (already on the system via qt6-wayland),
but Omarchy does not ship the development headers (`wayland-client.h` and friends).
This directory provides exactly the declarations the project needs, so no extra
packages are required.

- `wayland-util.h`, `wayland-client-core.h`, `wayland-version.h`
  — verbatim from the Wayland project (gitlab.freedesktop.org/wayland/wayland,
  tag 1.26.0, MIT; original copyright notices kept in each file).
- `wayland-client.h` — small glue header that pulls in the two generated
  protocol headers below.
- `wayland_core_gen.{h,c}` — generated with `wayland-scanner` (1.26.0) from the
  core protocol `wayland.xml` (Wayland 1.26.0). Only `wl_seat` is actually used,
  but the scanner emits the whole protocol.
- `ext_idle_notify_gen.{h,c}` — generated with `wayland-scanner` (1.26.0) from
  `/usr/share/wayland-protocols/staging/ext-idle-notify/ext-idle-notify-v1.xml`.

If you ever get a system with the real dev headers installed, you can delete
this directory and `#include <wayland-client.h>` instead.
