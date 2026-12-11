#pragma once

#include <stdint.h>

// UI events FieldMesh needs on top of upstream's MeshEventListener (src/helpers/MeshEventListener.h).
// Kept separate so the upstream interface stays unchanged. MyMesh holds one pointer to it,
// the FieldMesh UITask registers itself in begin() via the_mesh.setFieldMeshUi(this).
class FieldMeshUiListener {
public:
  // the RTC jumped by delta_secs (time sync from the app or GPS): shift stored timestamps (issue #23)
  virtual void onClockAdjusted(int32_t delta_secs) { (void)delta_secs; }
  virtual ~FieldMeshUiListener() { }
};
