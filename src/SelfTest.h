#pragma once

namespace rr {

// Headless deterministic logic tests for rules, generator fairness, save data and physics.
// Returns the number of failed checks (0 = all passed). Used by `RiftRush.exe --self-test`.
int RunSelfTests(bool verbose = true);

} // namespace rr
