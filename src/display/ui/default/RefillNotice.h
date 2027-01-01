#ifndef REFILLNOTICE_H
#define REFILLNOTICE_H

// What the brew screen says while the boiler refill runs (openspec/specs/boiler-refill/spec.md): "Refilling boiler",
// "Keep the steam valve closed", and "Standby follows" while standby waits for it. Built in code over the generated
// brew screen's profile area. Call from the UI task only.
namespace refill_notice {

// Shows or hides the notice. Does nothing while the brew screen does not exist.
void update(bool refilling, bool standbyFollows);

} // namespace refill_notice

#endif // REFILLNOTICE_H
