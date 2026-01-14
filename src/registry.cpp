#include "registry.h"
#include "layout.h"

namespace thudorm {

static std::unique_ptr<Registry> inst;

Registry &Registry::instance() {
  if (inst.get() == nullptr) {
    inst = std::unique_ptr<Registry>(new Registry());
  }
  return *inst;
}

Registry::Registry() : layout(generate_thu_layout()) {}

void Registry::register_all_rooms_to(AssignmentState &state) const {
  auto all_rooms = collect_rooms(layout);
  const auto &state_rooms = state.get_rooms();
  for (const auto &room : all_rooms) {
    if (state_rooms.find(room) == state_rooms.end()) {
      std::string building;
      auto pos = room.find('-');
      building = room.substr(0, pos);
      state.register_room(Room{room, building});
    }
  }
}

} // namespace thudorm
