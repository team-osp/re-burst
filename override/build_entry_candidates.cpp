// sonar-override: psov3 .text:0x803EBEFC portability
// Uses ask_text_buffer.bytes directly instead of ASK_RECORD_BUFFER(ask_display_prefix.text), which assumes the
// GameCube linker places ask_text_buffer immediately after ask_display_prefix in memory.
AskTextNode *build_entry_candidates(const AskEntryPrefix *entry) {
    s32 count;
    AskTextNode *first;
    AskTextNode *tl;
    AskTextNode *head;
    const AskItemNode *t;
    AskTextNode *tail;
    u8 *p;

    t = entry->source;
    if (t == NULL || t->off == 0) {
def:
        return new_raw_text_node(entry->off);
    }
    if ((u32)t->x4 == 0xFFFFFFFFU) {
        if (t->a != 0x1F) {
            goto def;
        }
        if (format_number_text_all_modes(ask_scratch_storage + ask_text_cursor_pos, t->off,
                                         reinterpret_cast<AskTextRecord *>(ask_text_buffer.bytes), &count) > 0) {
            goto build;
        }
        goto def;
    } else {
        if (read_ask_chunk(t->x4, t->a, t->b, ask_text_buffer.bytes, &count) <= 0) {
            goto def;
        }
    }
build:
    p = ask_text_buffer.bytes;
    tail = NULL;
    head = NULL;
    while (count > 0) {
        if (build_text_node_chain(reinterpret_cast<AskTextRecord *>(p), t, t->off, &first, &tl) == NULL) {
            free_ask_text_chain(head);
            return NULL;
        }
        if (head == NULL) {
            head = first;
            tail = tl;
        } else {
            tail->next = first;
            tail = tl;
        }
        p += 5;
        while (*p++ != 0) {
        }
        if ((uaddr)p & 1) {
            p++;
        }
        count--;
    }
    return head;
}
