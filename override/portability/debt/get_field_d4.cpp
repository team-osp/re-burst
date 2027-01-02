// sonar-override: psov3 .text:0x801F34C0 portability
// The number a quest calls its speaking objects by. The console reads the word at 0xD4 of any object, which in a
// terminal, a capsule and a monument (TOInfo) is script_id; the host's layout puts that elsewhere, and callers
// cast non-TOInfo entities to TOInfo * as well. Check the class name before reading script_id.
#include "pso/object/lab/TOCapsuleLabo.h"
#include "pso/object/mine/TOComputerMachine01.h"
#include "pso/object/ruins/TOCapsuleAncient01.h"
#include "pso/object/ruins/TOMonumentAncient01.h"

s32 get_info_script_id(TOInfo *info) {
    if (info->has_name(TOCapsuleAncient01::class_name) || info->has_name(TOCapsuleLabo::class_name) ||
        info->has_name(TOComputerMachine01::class_name) || info->has_name(TOMonumentAncient01::class_name)) {
        return info->script_id;
    }
    return 0;
}
