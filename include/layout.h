#pragma once

#include "serialize.h"
#include "state.h"

namespace thudorm {

// Generate the default THU dorm layout equivalent to layout.yaml
// Structure: {
//   "紫荆学生公寓十一号楼": [ ["101A","101B",...], ...,
//   ["701",["702A","702B"],"703"], ... ], "紫荆学生公寓十二号楼": [
//   ["101A","101B",...], ..., ["701A",["702A","702B"],"703A"] ]
// }
Value generate_thu_layout();

// Helper: flatten the layout JSON into list of room ids.
std::vector<RoomId> collect_rooms(const Value &layout);

} // namespace thudorm
