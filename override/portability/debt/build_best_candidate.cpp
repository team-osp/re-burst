// sonar-override: psov3 .text:0x803EC460 portability
// Uses ask_text_buffer.bytes directly instead of ASK_RECORD_BUFFER(ask_display_prefix.text), which assumes the
// GameCube linker places ask_text_buffer immediately after ask_display_prefix in memory.
void build_best_candidate(s32 pos, s32 x) {
    AskTextNode *first;
    AskTextNode *tl;
    AskSlot *e;
    AskEntryNode *o;
    AskEntryNode *best;
    u16 bestv;
    u16 v;
    const AskItemNode *t;

    e = &ask_slot_chain_table[pos];
    best = NULL;
    bestv = 0;
    if (e->chain != NULL) {
        return;
    }
    if ((o = e->head) == (AskEntryNode *)-1) {
def:
        e->chain = new_raw_text_node(x);
        return;
    }
    for (; o != NULL; o = o->next) {
        if (o->prefix.off != x) {
            continue;
        }
        v = (o->prefix.source == NULL) ? 0 : calc_ask_entry_score(o, o->prefix.source->c);
        if (v > bestv || best == NULL) {
            bestv = v;
            best = o;
        }
    }
    if (best == NULL || (t = best->prefix.source) == NULL || t->off == 0) {
        goto def;
    }
    if ((u32)t->x4 == 0xFFFFFFFFU) {
        if (t->a != 0x1F) {
            goto def;
        }
        if (format_number_current_mode(ask_scratch_storage + pos, t->off,
                                       reinterpret_cast<AskTextRecord *>(ask_text_buffer.bytes)) > 0) {
            goto build;
        }
        goto def;
    } else {
        if (find_best_slot_entry(t->x4, t->a, t->b, reinterpret_cast<AskTextRecord *>(ask_text_buffer.bytes)) <= 0) {
            goto def;
        }
    }
build:
    e->chain = build_text_node_chain(reinterpret_cast<AskTextRecord *>(ask_text_buffer.bytes), t, t->off, &first, &tl);
}
