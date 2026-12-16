// Terrain: grids/resources.h names avrlib's resource manager, which reads strings and tables from the AVR's flash.
// Grids never uses it, so on the Mac the two templates are empty.
#ifndef TERRAIN_AVRLIB_RESOURCES_MANAGER_H_
#define TERRAIN_AVRLIB_RESOURCES_MANAGER_H_
namespace avrlib {
template<const prog_char* const* strings, const prog_uint16_t* const* lookup_tables> struct ResourcesTables { };
template<typename ResourceId, typename Tables> class ResourcesManager { };
}  // namespace avrlib
#endif
