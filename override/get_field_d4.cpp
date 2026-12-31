// sonar-override: psov3 .text:0x801F34C0 portability
// The number a quest calls its speaking objects by. The console reads the word at 0xD4 of any object, which in a
// terminal, a capsule and a monument (TOInfo) is script_id; the host's layout puts that elsewhere, and a message
// spoken by one of them, the Ruins capsule of "Fragments of a Memory", found no speaker and never opened.
#include "pso/object/lab/TOCapsuleLabo.h"
#include "pso/object/mine/TOComputerMachine01.h"
#include "pso/object/ruins/TOCapsuleAncient01.h"
#include "pso/object/ruins/TOMonumentAncient01.h"

s32 get_field_d4(void *p) {
    TOInfo *object = static_cast<TOInfo *>(p);
    if (object->has_name(TOCapsuleAncient01::class_name) || object->has_name(TOCapsuleLabo::class_name) ||
        object->has_name(TOComputerMachine01::class_name) || object->has_name(TOMonumentAncient01::class_name)) {
        return object->script_id;
    }
    return 0;
}
