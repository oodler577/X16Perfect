#include <ascii_charmap.h>
#include "document.h"
#include <cbm.h>
#include <cx16.h>
#include <string.h>

#define ROWS 26
#define WIDTH 80
#define CODE_ROWS 8
#define EDIT_ROWS (ROWS - CODE_ROWS - 1)
#define NORMAL 0x61
#define HEADER 0xb1
#define CODES 0xb7
#define CURSOR 0x1b
#define TAB 0x09
#define ESC 0x1b

extern void screen_setup(void);
extern unsigned bank_count(void);
extern unsigned ticks(void);
extern unsigned char modifiers(void);
extern void __fastcall__ draw_row(unsigned char row, const unsigned char *cells);
extern void __fastcall__ draw_changed_row(unsigned char row, const unsigned char *cells);
extern unsigned char __fastcall__ draw_color(unsigned char row, unsigned char column, unsigned char color);
extern void __fastcall__ draw_character(unsigned char row, unsigned char column, unsigned char c);

static unsigned char work[WIDTH * 2];
static unsigned char previous_status[WIDTH * 2];
static unsigned char line_bytes[192];
static Pos line_start[ROWS + 1];
static unsigned line_attr[ROWS + 1];
static Pos code_start[CODE_ROWS + 1];
static unsigned code_attr[CODE_ROWS + 1];
static bool codes_valid, codes_cursor_visible;
static unsigned char codes_cursor_row, codes_cursor_column, codes_cursor_color;
static Pos cursor;
static Pos mark;
static bool blocked, reveal, running = true;
static bool cursor_visible;
static unsigned char cursor_row, cursor_column, cursor_color;
static char filename[21];
static char query[49];
static Pos last_match_cursor;
static bool last_match_valid;
static unsigned clip_len;

static bool insert(const unsigned char *bytes, unsigned count);
static char recovery_name[12];

static bool hard_break(unsigned char c)
{
    return c == 10 || c == 12 || c == 0x90;
}

static const char banner[] = " X16Perfect | Document";
static const char shortcuts[] = " F3 Commands   F5 Files   F6 Bold   F8 Underline   F10 Save   Alt+F3 Codes";

static void paint(unsigned char *buffer, unsigned char color)
{
    unsigned char x;
    for (x = 0; x < WIDTH * 2; x += 2) {
        buffer[x] = ' ';
        buffer[x + 1] = color;
    }
}

static void text_row(unsigned char row, const char *text, unsigned char color)
{
    unsigned char x;
    paint(work, color);
    for (x = 0; x < WIDTH && text[x]; ++x) work[x * 2] = text[x];
    draw_row(row, work);
}

static void message(const char *text)
{
    text_row(27, text, HEADER);
}

static unsigned char key_wait(void)
{
    unsigned char key;
    do {
        key = cbm_k_getin();
    } while (!key);
    return key;
}

static void put_cell(unsigned char x, unsigned char c, unsigned char color)
{
    work[x * 2] = c;
    work[x * 2 + 1] = color;
}

static const char *code_label(unsigned char c, unsigned char value)
{
    switch (c) {
        case 10: return "[HRt]";
        case 0x90: return "[Del HRt]";
        case 0xa9: return "[Hyphen]";
        case 0xc0: return "[Character]";
        case 11: return "[SPg]";
        case 12: return "[HPg]";
        case 13: return "[SRt]";
        case 0xc1: return "[Tab/Align]";
        case 0xc3:
            if (value == 12) return "[Bold]";
            if (value == 14) return "[Under]";
            return "[Attr On]";
        case 0xc4:
            if (value == 12) return "[bold]";
            if (value == 14) return "[under]";
            return "[Attr Off]";
        case 0xd0:
            if (value == 1) return "[L/R Margins]";
            if (value == 2) return "[Line Spacing]";
            if (value == 4) return "[Tab Set]";
            if (value == 5) return "[T/B Margins]";
            if (value == 6) return "[Justification]";
            return "[Page Format]";
        case 0xd1: return "[Font]";
        case 0xd5: return "[Header/Footer]";
        case 0xd6: return "[Note]";
        default: return "[Code]";
    }
}

static void cursor_off(void)
{
    if (cursor_visible)
        draw_color(cursor_row + 1, cursor_column, cursor_color);
    cursor_visible = false;
    if (codes_cursor_visible) {
        draw_color(codes_cursor_row + 1, codes_cursor_column,
                   codes_cursor_color);
        codes_cursor_visible = false;
    }
}

static void render_pane(unsigned char first, unsigned char height,
                        unsigned char offset, Pos *starts, unsigned *attrs,
                        bool codes)
{
    Pos p, first_selected, last_selected, size = doc_size();
    Pos cache_first = size;
    unsigned n = 0, i, length, attr;
    Pos wrap;
    unsigned wrap_attr;
    unsigned char wrap_x;
    unsigned char y, x, c, param, color, xstart;
    const char *label;
    bool ends_line;
    first_selected = mark < cursor ? mark : cursor;
    last_selected = mark > cursor ? mark : cursor;
    p = starts[first];
    attr = attrs[first];
    for (y = first; y < height; ++y) {
        starts[y] = p;
        attrs[y] = attr;
        paint(work, NORMAL);
        x = wrap_x = 0;
        wrap = p;
        wrap_attr = attr;
        while (p < size && x < WIDTH) {
            if (p < cache_first || p - cache_first >= n) {
                n = doc_copy(p, line_bytes, sizeof(line_bytes));
                cache_first = p;
            }
            i = (unsigned)(p - cache_first);
            c = line_bytes[i];
            param = 0;
            if (c >= 0xc0) {
                length = doc_token(p);
                if (!length) length = 1;
                if (length > 1) param = doc_at(p + 1);
            } else {
                length = 1;
            }
            xstart = x;
            ends_line = hard_break(c);
            color = attr & (1u << 12) ? 0x67 : NORMAL;
            if (attr & (1u << 14)) color = 0x6d;
            if (blocked && p >= first_selected && p < last_selected) color = 0x16;
            if (c >= 32 && c <= 126) {
                put_cell(x++, c, color);
            } else if (codes) {
                label = code_label(c, param);
                if (strlen(label) > WIDTH - x && x) break;
                while (*label && x < WIDTH) put_cell(x++, *label++, color == 0x16 ? color : CODES);
            } else if (c == 0xa9) {
                put_cell(x++, 45, color);
            } else if (c == 0xc1) {
                x = (x | 7) + 1;
            } else if (c == 13 || c == 11 || c == 0xa0) {
                put_cell(x++, ' ', color);
            } else if (c == 0xc0) {
                put_cell(x++, '?', color);
            }
            if (xstart == x && ends_line && p == cursor) put_cell(x, ' ', color);
            if ((c == 0xc3 || c == 0xc4) && length == 3 && param < 16) {
                if (c == 0xc3) attr |= 1u << param;
                else attr &= ~(1u << param);
            }
            p += length;
            if (ends_line) break;
            if (c == ' ' || (!codes && c == 13)) {
                wrap = p;
                wrap_attr = attr;
                wrap_x = x;
            }
        }
        if (!codes && x == WIDTH && p < size && wrap > starts[y] &&
            doc_at(p) > ' ' && doc_at(p - 1) > ' ') {
            x = wrap_x;
            p = wrap;
            attr = wrap_attr;
            while (wrap_x < WIDTH) put_cell(wrap_x++, ' ', NORMAL);
        }
        if (offset < ROWS) draw_changed_row(y + offset + 1, work);
    }
    starts[height] = p;
    attrs[height] = attr;
}

static unsigned char edit_rows(void)
{
    return reveal ? EDIT_ROWS : ROWS;
}

static void render_from(unsigned char first)
{
    render_pane(first, edit_rows(), 0, line_start, line_attr, false);
    codes_valid = false;
}

static unsigned char locate_row(Pos p)
{
    unsigned char row = 0;
    while (row < edit_rows() - 1 && line_start[row + 1] <= p &&
           line_start[row + 1] > line_start[row]) ++row;
    if (p == doc_size() && row && line_start[row] == p &&
        !hard_break(doc_at(doc_previous(p))))
        --row;
    return row;
}

static unsigned char pane_column(Pos p, Pos end, bool codes)
{
    unsigned char c, x = 0;
    unsigned n, index = 0, count = 0;
    while (p < end && x < WIDTH) {
        if (index >= count) {
            count = doc_copy(p, line_bytes, sizeof(line_bytes));
            index = 0;
        }
        c = line_bytes[index];
        n = c >= 0xc0 ? doc_token(p) : 1;
        if (!n) n = 1;
        if (c >= 32 && c <= 126) ++x;
        else if (codes) x += strlen(code_label(c, n > 1 ? doc_at(p + 1) : 0));
        else if (c == 0xc1) x = (x | 7) + 1;
        else if (c == 0xc0 || c == 0xa9 || c == 13 || c == 11 || c == 0xa0) ++x;
        p += n;
        if (n >= count - index) index = count;
        else index += n;
    }
    return x < WIDTH ? x : WIDTH - 1;
}

static unsigned char column_at(unsigned char row, Pos target)
{
    Pos end = line_start[row + 1];
    return pane_column(line_start[row], end < target ? end : target, false);
}

static void show_codes_cursor(unsigned char row)
{
    unsigned char code_row = 0;
    unsigned char column;
    if (!codes_valid || cursor < code_start[0] ||
        (cursor >= code_start[CODE_ROWS] && cursor < doc_size())) {
        code_start[0] = line_start[row];
        code_attr[0] = line_attr[row];
        render_pane(0, CODE_ROWS, EDIT_ROWS + 1, code_start, code_attr, true);
        codes_valid = true;
    }
    while (code_row + 1 < CODE_ROWS && code_start[code_row + 1] <= cursor &&
           code_start[code_row] < code_start[code_row + 1]) ++code_row;
    if (cursor < code_start[code_row] || cursor > code_start[code_row + 1]) return;
    column = pane_column(code_start[code_row], cursor, true);
    code_row += EDIT_ROWS + 1;
    codes_cursor_color = draw_color(code_row + 1, column, CURSOR);
    codes_cursor_row = code_row;
    codes_cursor_column = column;
    codes_cursor_visible = true;
}

static void show_cursor_at(unsigned char row, unsigned char column)
{
    cursor_row = row;
    cursor_column = column;
    cursor_color = draw_color(cursor_row + 1, cursor_column, CURSOR);
    cursor_visible = true;
}

static void status(void)
{
    static char bar[80];
    strcpy(bar, " ");
    strcat(bar, filename[0] ? filename : "Untitled");
    if (doc_changed) strcat(bar, "   Modified");
    if (reveal) strcat(bar, "   Codes");
    if (doc_readonly) strcat(bar, "   Read only");
    if (blocked) strcat(bar, "   Block");
    if (strcmp((char *)previous_status, bar)) {
        strcpy((char *)previous_status, bar);
        text_row(28, bar, HEADER);
    }
}

static void restore(void)
{
    previous_status[0] = 0;
    render_from(0);
    if (reveal) text_row(EDIT_ROWS + 1, " Reveal Codes", HEADER);
    text_row(0, banner, HEADER);
    message("");
    status();
    text_row(29, shortcuts, HEADER);
}

static unsigned attributes_before(Pos end)
{
    Pos p = 0;
    unsigned attr = 0, n;
    unsigned char code, value;
    while (p < end) {
        code = doc_at(p);
        n = doc_token(p);
        if ((code == 0xc3 || code == 0xc4) && n == 3) {
            value = doc_at(p + 1);
            if (value < 16) {
                if (code == 0xc3) attr |= 1u << value;
                else attr &= ~(1u << value);
            }
        }
        p += n ? n : 1;
    }
    return attr;
}

static void anchor_at(Pos target)
{
    Pos starts[2], p;
    unsigned attrs[2];
    starts[0] = target;
    while (starts[0]) {
        p = doc_previous(starts[0]);
        if (hard_break(doc_at(p))) break;
        starts[0] = p;
    }
    attrs[0] = attributes_before(starts[0]);
    while (starts[0] < target) {
        render_pane(0, 1, ROWS, starts, attrs, false);
        if (starts[1] > target ||
            (starts[1] == doc_size() && !hard_break(doc_at(doc_previous(starts[1])))))
            break;
        starts[0] = starts[1];
        attrs[0] = attrs[1];
    }
    line_start[0] = starts[0];
    line_attr[0] = attrs[0];
    render_from(0);
}

static bool below_view(Pos position, unsigned char height)
{
    Pos end = line_start[height];
    return position > end || (position == end && end > line_start[height - 1] &&
           (end < doc_size() || hard_break(doc_at(doc_previous(end)))));
}

static void scroll_down(unsigned char height)
{
    line_start[0] = line_start[height / 2];
    line_attr[0] = line_attr[height / 2];
    render_from(0);
}

static void show_position(void)
{
    unsigned char height = edit_rows();
    if (below_view(cursor, height) && line_start[height / 2] > line_start[0] &&
        cursor - line_start[height] <= 1)
        scroll_down(height);
    if (cursor < line_start[0] || below_view(cursor, height))
        anchor_at(cursor);
    {
        unsigned char row = locate_row(cursor);
        show_cursor_at(row, column_at(row, cursor));
        if (reveal) show_codes_cursor(row);
    }
}

static bool prompt_edit(const char *caption, char *input, unsigned char limit, bool replace_default)
{
    char bar[96];
    unsigned char length = strlen(input);
    unsigned char key;
    for (;;) {
        strcpy(bar, " ");
        strcat(bar, caption);
        strcat(bar, " ");
        strcat(bar, input);
        message(bar);
        key = key_wait();
        if (key == ESC || key == CH_STOP || key == CH_F1) {
            message("");
            return false;
        }
        if (key == CH_ENTER) {
            message("");
            return true;
        }
        if (key == CH_DEL && length) {
            input[--length] = 0;
            replace_default = false;
        } else if (key >= 32 && key <= 126) {
            if (replace_default) length = 0;
            replace_default = false;
            if (length < limit) {
                input[length++] = key;
                input[length] = 0;
            }
        }
    }
}

static bool prompt(const char *caption, char *input, unsigned char limit)
{
    return prompt_edit(caption, input, limit, false);
}

static signed char decision(const char *question)
{
    unsigned char key;
    message(question);
    do {
        key = key_wait();
    } while (key != 'Y' && key != 'y' && key != 'N' && key != 'n' &&
             key != ESC && key != CH_STOP && key != CH_F1 && key != CH_ENTER);
    message("");
    if (key == ESC || key == CH_STOP || key == CH_F1) return -1;
    return key == 'Y' || key == 'y';
}

static bool confirm(const char *question)
{
    return decision(question) == 1;
}

static bool valid_name(const char *name)
{
    unsigned char c;
    if (!*name || !strcmp(name, ".") || !strcmp(name, "..")) return false;
    while ((c = *name++) != 0)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-'))
            return false;
    return true;
}

static bool save_as(DocFormat format)
{
    char name[21], question[40];
    DocSaveResult result;
    strcpy(name, format == DOC_FORMAT_NATIVE ? filename : "");
    if (!prompt("Document to be saved:", name, 20)) return false;
    if (!valid_name(name)) {
        message("Use letters, numbers, dots, underscores or hyphens");
        return false;
    }
    result = doc_save_as(name, false, format);
    if (result == DOC_SAVE_EXISTS) {
        strcpy(question, "Replace ");
        strcat(question, name);
        strcat(question, "? No (Yes)");
        if (!confirm(question)) return false;
        result = doc_save_as(name, true, format);
    }
    if (result == DOC_SAVE_OK) {
        if (format == DOC_FORMAT_NATIVE) {
            strcpy(filename, name);
            if (!stricmp(name, recovery_name)) recovery_name[0] = 0;
        }
        if (doc_error) message(doc_error);
        else message("Document saved");
        return true;
    } else {
        message(doc_error);
        return false;
    }
}

static bool save(void)
{
    return save_as(DOC_FORMAT_NATIVE);
}

static void text_out(void)
{
    unsigned char key;
    message(" Text Out: 1 DOS Text   4 WP4.2   F1 Cancel");
    key = key_wait();
    if (key == '1') save_as(DOC_FORMAT_TEXT);
    else if (key == '4') save_as(DOC_FORMAT_WP42);
    else message("");
}

static void request_exit(void)
{
    signed char answer;
    if (doc_changed) {
        answer = decision("Save document? (N)");
        if (answer < 0 || (answer && !save())) return;
    }
    if (confirm("Exit X16Perfect? (N)")) running = false;
}

static bool retrieve(const char *name)
{
    if (!valid_name(name)) {
        message("Invalid filename");
        return false;
    }
    if (doc_size()) {
        if (!doc_insert_file(name, cursor)) {
            message(doc_error);
            return false;
        }
        {
            unsigned char row = locate_row(cursor);
            render_from(row ? row - 1 : 0);
        }
        return true;
    }
    if (!doc_load(name)) {
        message(doc_error);
        return false;
    }
    strcpy(filename, name);
    clip_len = 0;
    recovery_name[0] = 0;
    cursor = mark = line_start[0] = line_attr[0] = 0;
    blocked = false;
    restore();
    if (doc_readonly) message("Unsupported formatting. Viewing is supported in read-only mode.");
    return true;
}

static void retrieve_prompt(void)
{
    char name[21] = "";
    if (!blocked && prompt("Document to be retrieved:", name, 20) && name[0])
        retrieve(name);
}

static bool valid_pattern(const char *pattern)
{
    char name[21];
    unsigned char i;
    strcpy(name, pattern);
    for (i = 0; name[i]; ++i)
        if (name[i] == '*' || name[i] == '?') name[i] = 'a';
    return valid_name(name);
}

static void list_files(void)
{
    struct cbm_dirent entry;
    static char names[40][17];
    char pattern[21] = "*.*";
    char path[24], title[52];
    unsigned char count = 0, n = 0, k, at, top;
    if (blocked || !prompt_edit("Dir", pattern, 20, true)) return;
    if (!valid_pattern(pattern)) {
        message("Enter a filename or wildcard for device 8");
        return;
    }
    strcpy(path, "$:");
    strcat(path, strcmp(pattern, "*.*") ? pattern : "*");
    if (cbm_opendir(3, 8, path)) {
        message("Unable to read device 8");
        return;
    }
    while (count < sizeof(names) / sizeof(names[0]) && !cbm_readdir(3, &entry)) {
        if (entry.type == CBM_T_PRG || entry.type == CBM_T_SEQ) {
            at = count++;
            while (at && strcmp(names[at - 1], entry.name) > 0) {
                strcpy(names[at], names[at - 1]);
                --at;
            }
            memcpy(names[at], entry.name, 16);
            names[at][16] = 0;
        }
    }
    cbm_closedir(3);
    strcpy(title, " X16Perfect | Directory ");
    strcat(title, pattern);
    for (;;) {
        text_row(0, title, HEADER);
        top = n < ROWS ? 0 : ROWS;
        for (k = 0; k < ROWS; ++k)
            text_row(k + 1, top + k < count ? names[top + k] : "",
                     top + k == n && count ? CURSOR : NORMAL);
        message(" 1 Retrieve   < > Page   F1 Cancel");
        k = key_wait();
        if (k == '<') n = 0;
        if (k == '>' && count > ROWS) n = ROWS;
        if ((k == CH_CURS_UP || k == CH_CURS_LEFT) && n) --n;
        if ((k == CH_CURS_DOWN || k == CH_CURS_RIGHT) && n + 1 < count) ++n;
        if (k == CH_F1 || k == CH_STOP || k == ESC) {
            restore();
            return;
        }
        if (k == '1' && count &&
            (!doc_size() || confirm("Retrieve into current document? No (Yes)"))) {
            restore();
            retrieve(names[n]);
            return;
        }
    }
}

static bool search_char(unsigned char c, unsigned char wanted)
{
    if (c == 13 || c == 0xa0) c = ' ';
    if (c == 0xa9) c = '-';
    if (c >= 'A' && c <= 'Z' && wanted >= 'a' && wanted <= 'z') c += 'a' - 'A';
    return c == wanted;
}

/* Search only complete tokens. Lowercase letters match either case. */
static bool match_text(Pos start, Pos limit, Pos *end)
{
    const char *needle = query;
    while (*needle && start < limit)
        if (!search_char(doc_at(start++), *needle++)) return false;
    *end = start;
    return !*needle;
}

static bool search_cancelled(void)
{
    unsigned char key = cbm_k_getin();
    return key == CH_F1 || key == CH_STOP;
}

static bool find_text(Pos *start, Pos *end, Pos lower, Pos upper, bool backward)
{
    Pos from = *start;
    unsigned cached, index, length;
    unsigned char c, poll = 0, wanted = query[0];
    if (backward) {
        while (from >= lower && from < upper) {
            if (match_text(from, upper, end)) {
                *start = from;
                return true;
            }
            if (from == lower || (!(++poll & 31) && search_cancelled())) break;
            from = doc_previous(from);
        }
        return false;
    }
    while (from < upper) {
        cached = upper - from < sizeof(line_bytes) ? (unsigned)(upper - from) : sizeof(line_bytes);
        cached = doc_copy(from, line_bytes, cached);
        if (!cached) break;
        index = 0;
        while (index < cached) {
            c = line_bytes[index];
            if (c >= 0xc0) {
                length = doc_token(from + index);
                if (length >= cached - index) {
                    from += length;
                    break;
                }
                index += length ? length : 1;
            } else {
                if (search_char(c, wanted) && match_text(from + index, upper, end)) {
                    *start = from + index;
                    return true;
                }
                ++index;
            }
        }
        from += index;
        if (search_cancelled()) break;
    }
    return false;
}

static bool search_prompt(const char *caption, char *input, bool *backward)
{
    char bar[80];
    unsigned char length = strlen(input), key;
    bool entered = false;
    for (;;) {
        strcpy(bar, caption);
        strcat(bar, *backward ? " backward: " : " forward: ");
        strcat(bar, input);
        message(bar);
        key = key_wait();
        if (key == CH_F1 || key == CH_STOP) {
            message("");
            return false;
        }
        if (key == CH_F2 || key == CH_ENTER || key == ESC) return true;
        if (!entered && (key == CH_CURS_UP || key == CH_CURS_DOWN))
            *backward = key == CH_CURS_UP;
        if (key == CH_DEL && length) {
            entered = true;
            input[--length] = 0;
        } else if (key >= 32 && key <= 126) {
            if (!entered) length = 0;
            entered = true;
            if (length < 48) input[length++] = key;
            input[length] = 0;
        }
    }
}

static bool search(bool backward, bool replace)
{
    char term[49], replacement[49] = "";
    Pos original = cursor, start, end, lower = 0, upper = doc_size();
    bool replaced = false, found = false;
    signed char ask = 0, answer;
    unsigned count;
    if (replace) {
        if (doc_readonly) {
            message("Document is read-only");
            return false;
        }
        ask = decision(" Confirm each replacement? (Y/N)");
        if (ask < 0) return false;
    }
    strcpy(term, query);
    if (!search_prompt(" Search", term, &backward) || !term[0]) return false;
    if (replace && !search_prompt(" Replace", replacement, &backward)) return false;
    if (blocked && replace) {
        lower = mark < cursor ? mark : cursor;
        upper = mark > cursor ? mark : cursor;
    }
    start = blocked && replace ? (backward ? upper : lower) : cursor;
    if (!replace && last_match_valid && original == last_match_cursor &&
        !strcmp(term, query) && !backward && start < upper)
        start += doc_token(start);
    if (backward && start) start = doc_previous(start);
    else if (backward && !start) return false;
    strcpy(query, term);
    count = strlen(replacement);
    message(" Searching. F1 cancels.");
    while (find_text(&start, &end, lower, upper, backward)) {
        found = true;
        cursor = start;
        if (!replace) {
            last_match_cursor = cursor;
            last_match_valid = true;
            break;
        }
        answer = 1;
        if (ask) {
            render_from(0);
            show_position();
            answer = decision(" Replace this match? (Y/N)");
            cursor_off();
            if (answer < 0) break;
        }
        if (answer) {
            if (!doc_replace(start, end, replacement, count)) {
                message("Replacement exceeds document capacity");
                return replaced;
            }
            upper = upper - (end - start) + count;
            if (blocked && mark > start) mark = mark - (end - start) + count;
            if (line_start[0] > start) {
                line_start[0] = 0;
                line_attr[0] = 0;
            }
            end = start + count;
            replaced = true;
        }
        if (backward && start > lower) start = doc_previous(start);
        else if (backward) break;
        else start = end;
    }
    message(found ? (replace ? " Replace finished" : " Found") : " No match");
    return replaced;
}

#define VERA_REG (*(volatile unsigned char *)0x9f20)
#define VERA_AH (*(volatile unsigned char *)0x9f22)
#define VERA_DATA (*(volatile unsigned char *)0x9f23)
#define VERA_CONTROL (*(volatile unsigned char *)0x9f25)
#define VERA_VIDEO (*(volatile unsigned char *)0x9f29)
#define VERA_SCALE_X (*(volatile unsigned char *)0x9f2a)
#define VERA_SCALE_Y (*(volatile unsigned char *)0x9f2b)
#define VERA_LAYER_CONFIG (*(volatile unsigned char *)0x9f2d)
#define VERA_LAYER_TILEBASE (*(volatile unsigned char *)0x9f2f)

static void bitmap_run(unsigned address, unsigned count, unsigned char pixel)
{
    VERA_REG = address;
    *(volatile unsigned char *)0x9f21 = address >> 8;
    VERA_AH = 0x10;
    while (count--) VERA_DATA = pixel;
}

static unsigned word_at(Pos p)
{
    unsigned lo = doc_at(p);
    return lo | (unsigned)doc_at(p + 1) << 8;
}

static void page_margins(Pos p, unsigned *margins)
{
    unsigned char subgroup = doc_at(p + 1);
    if (subgroup == 1 || subgroup == 5) {
        unsigned char index = subgroup == 1 ? 0 : 2;
        margins[index] = word_at(p + 8);
        margins[index + 1] = word_at(p + 10);
    }
}

/* The preview rasterizes page and text metrics in 320x240. One byte is two pixels. */
static void view_document(void)
{
    Pos p = 0, starts[32], size = doc_size();
    unsigned margins[4], n, row, address;
    unsigned char page = 0, c, key, x, cols, max_rows, page_x, page_y;
    unsigned char config, tilebase, video, sx, sy, attr;
    bool done = false;
    VERA_CONTROL = 0;
    config = VERA_LAYER_CONFIG;
    tilebase = VERA_LAYER_TILEBASE;
    video = VERA_VIDEO;
    sx = VERA_SCALE_X;
    sy = VERA_SCALE_Y;
    VERA_LAYER_CONFIG = 6;
    VERA_LAYER_TILEBASE = 0;
    VERA_SCALE_X = VERA_SCALE_Y = 64;
    VERA_VIDEO = (video & 15) | 16;
    starts[0] = 0;
    do {
        p = 0;
        for (n = 0; n < 4; ++n) margins[n] = 1200;
        while (p < size) {
            n = doc_token(p);
            if (p >= starts[page] && (doc_at(p) != 0xd0 || n != 16)) break;
            if (n == 16 && doc_at(p) == 0xd0) page_margins(p, margins);
            p += n ? n : 1;
        }
        page_x = margins[0] / 120 > 45 ? 45 : margins[0] / 120;
        page_y = margins[2] / 60 > 90 ? 90 : margins[2] / 60;
        cols = 82 - page_x - (margins[1] / 120 > 35 ? 35 : margins[1] / 120);
        max_rows = (218 - page_y - (margins[3] / 60 > 90 ? 90 : margins[3] / 60)) / 3;
        bitmap_run(0, 38400u, 0xcc);
        for (row = 10; row < 230; ++row) bitmap_run(row * 160 + 37, 86, 0x11);
        row = 11 + page_y;
        x = attr = 0;
        while (p < size && row < 11u + page_y + 3u * max_rows) {
            c = doc_at(p);
            n = doc_token(p);
            p += n ? n : 1;
            if (c == 12) break;
            if ((c == 0xc3 || c == 0xc4) && n == 3) {
                unsigned char style = doc_at(p - 2);
                if (style == 12 || style == 14) {
                    unsigned char bit = style == 12 ? 1 : 2;
                    if (c == 0xc3) attr |= bit;
                    else attr &= ~bit;
                }
                continue;
            }
            if (c == 10 || c == 0x90) {
                row += 3;
                x = 0;
                continue;
            }
            if (c == 0xc1) x = (x | 7) + 1;
            else if ((c >= 32 && c <= 126) || c == 0xc0 || c == 0xa9 || c == 0xa0 || c == 13 || c == 11) {
                if (c != 32 && c != 0xa0 && c != 13 && c != 11) {
                    address = row * 160 + 39 + page_x + x;
                    bitmap_run(address, 1, attr & 1 ? 0x00 : 0xaa);
                    if (attr & 2) bitmap_run(address + 160, 1, 0x00);
                }
                ++x;
            }
            if (x >= cols) {
                x = 0;
                row += 3;
            }
        }
        do {
            key = key_wait();
            if (key == CH_F1 || key == CH_F7 || key == ESC || key == CH_STOP)
                done = true;
            else if ((key == CH_CURS_LEFT || key == CH_CURS_UP) && page) {
                --page;
                break;
            } else if ((key == CH_CURS_RIGHT || key == CH_CURS_DOWN || key == CH_ENTER) &&
                       p < size && page < 31) {
                starts[++page] = p;
                break;
            }
        } while (!done);
    } while (!done);
    VERA_CONTROL = 0;
    VERA_LAYER_CONFIG = config;
    VERA_LAYER_TILEBASE = tilebase;
    VERA_SCALE_X = sx;
    VERA_SCALE_Y = sy;
    VERA_VIDEO = video;
}

static void output_menu(bool setup)
{
    unsigned char key, selected = 0, i, count;
    char argument[21];
    static const char *const printing[] = {
        "1  Full Document", "2  Page", "3  Document on Disk", "4  Control Printer",
        "5  Multiple Pages", "6  View Document", "7  Initialize Printer",
        "S  Select Printer", "B  Binding Offset", "N  Number of Copies",
        "U  Multiple Copies", "G  Graphics Quality", "T  Text Quality"
    };
    static const char *const printer[] = {
        "1  Select Printer", "2  Add Printer", "3  Edit Printer",
        "4  Delete Printer", "5  Set Port"
    };
    static const char print_keys[] = "1234567sbnugt";
    const char *const *choices = setup ? printer : printing;
    count = setup ? sizeof(printer) / sizeof(printer[0]) :
                    sizeof(printing) / sizeof(printing[0]);
    for (;;) {
        text_row(0, setup ? " X16Perfect | Printer setup" : " X16Perfect | Print", HEADER);
        for (i = 0; i < ROWS; ++i)
            text_row(i + 1, i < count ? choices[i] : (const char *)"", i == selected ? CURSOR : NORMAL);
        message(" Select with a key or the arrows. F1 or 0 exits.");
        key = key_wait();
        if (key == CH_F1 || key == CH_STOP || key == ESC || key == '0') break;
        if (key == CH_CURS_UP && selected) --selected;
        if (key == CH_CURS_DOWN && selected + 1 < count) ++selected;
        if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
        if (key != CH_ENTER) {
            for (i = 0; i < count; ++i)
                if (key == (setup ? '1' + i : print_keys[i])) break;
            if (i == count) continue;
            selected = i;
        }
        if (!setup && selected == 5) {
            view_document();
        } else if (!setup && (selected == 7 || selected == 3)) {
            output_menu(true);
        } else if (!setup && (selected == 2 || selected == 4 ||
                             (selected >= 8 && selected <= 9))) {
            argument[0] = 0;
            if (prompt(choices[selected], argument, 20) &&
                confirm("Confirm this choice? (N)")) break;
        } else if (confirm(setup ? "Confirm setup choice? (N)" : "Confirm print choice? (N)")) {
            break;
        }
    }
    restore();
}

static void put_word(unsigned char *where, unsigned value)
{
    where[0] = (unsigned char)value;
    where[1] = (unsigned char)(value >> 8);
}

static bool margin_value(const char *label, unsigned *value)
{
    char input[5] = "";
    unsigned result = 0;
    const char *digit;
    if (!prompt(label, input, 4) || !*input) return false;
    for (digit = input; *digit; ++digit) {
        if (*digit < '0' || *digit > '9') {
            message("Enter a whole number from 0 to 6000");
            return false;
        }
        result = result * 10 + *digit - '0';
    }
    if (result > 6000) {
        message("Margin exceeds 5 inches");
        return false;
    }
    *value = result;
    return true;
}

static void layout(void)
{
    unsigned first, second;
    unsigned char key;
    unsigned char code[16] = {0xd0, 1, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0, 12, 0, 1, 0xd0};
    unsigned char page = 12;
    message(" H Left/right margins   V Top/bottom margins   B Hard page break   F1 Cancel");
    key = key_wait();
    message("");
    if (key == 'b' || key == 'B') {
        insert(&page, 1);
    } else if (key == 'h' || key == 'H' || key == 'v' || key == 'V') {
        bool vertical = key == 'v' || key == 'V';
        if (!margin_value(vertical ? "Top margin (1200ths of an inch)" :
                                     "Left margin (1200ths of an inch)", &first) ||
            !margin_value(vertical ? "Bottom margin (1200ths of an inch)" :
                                     "Right margin (1200ths of an inch)", &second))
            return;
        if (vertical) code[1] = code[14] = 5;
        put_word(code + 8, first);
        put_word(code + 10, second);
        if (insert(code, sizeof(code))) message("Margins recorded in document");
    }
}

static void commands(void)
{
    unsigned char key, row;
    static const char *const items[] = {
        " F2 Search                 Shift+F10 Retrieve",
        " F4 Indent                 Alt+F4 Block",
        " F5 List Files             F6 Bold",
        " F7 Exit                   F8 Underline",
        " F10 Save                  Alt+F3 Reveal Codes",
        " Ctrl+C Copy block         Ctrl+X Cut block",
        " Ctrl+V Paste block",
        " P Print                   S Printer Setup",
        " N New Document            L Layout"
    };
    text_row(0, " X16Perfect | Commands", HEADER);
    for (row = 0; row < ROWS; ++row)
        text_row(row + 1, row < sizeof(items) / sizeof(items[0]) ? items[row] : (const char *)"", NORMAL);
    message(" P Print   S Printer setup   R Retrieve   T Text Out   N New   F1 Cancel");
    key = key_wait();
    restore();
    if (key == 'P' || key == 'p') output_menu(false);
    if (key == 'L' || key == 'l') { layout(); render_from(0); }
    if (key == 'S' || key == 's') output_menu(true);
    if (key == 'R' || key == 'r') retrieve_prompt();
    if (key == 'T' || key == 't') text_out();
    if ((key == 'N' || key == 'n') &&
        (!doc_changed || confirm("Discard edits to current document? (N)"))) {
        doc_clear();
        recovery_name[0] = 0;
        clip_len = 0;
        cursor = mark = line_start[0] = line_attr[0] = 0;
        blocked = false;
        filename[0] = 0;
        restore();
    }
}

static bool insert(const unsigned char *bytes, unsigned count)
{
    if (!doc_insert(cursor, bytes, count)) {
        message(doc_readonly ? "Document is read-only" : "Insufficient document memory");
        return false;
    }
    cursor += count;
    return true;
}

static bool append_visible(unsigned char key, unsigned char row)
{
    unsigned char col = cursor_column;
    unsigned char i, color;
    unsigned attr;
    if (blocked || reveal || doc_readonly || cursor != doc_size() ||
        col >= WIDTH - 2 || row != cursor_row)
        return false;
    if (!doc_insert(cursor, &key, 1)) return false;
    ++cursor;
    for (i = row + 1; i <= ROWS; ++i) ++line_start[i];
    attr = line_attr[ROWS];
    color = NORMAL;
    if (attr & (1u << 12)) color = 0x67;
    if (attr & (1u << 14)) color = 0x6d;
    draw_character(row + 1, col, key);
    draw_color(row + 1, col, color);
    show_cursor_at(row, col + 1);
    status();
    return true;
}

static void attribute(unsigned char value)
{
    unsigned char code[] = {0xc3, 0, 0xc3};
    Pos p = line_start[locate_row(cursor)];
    unsigned n;
    bool active = (line_attr[locate_row(cursor)] & (1u << value)) != 0;
    while (p < cursor) {
        n = doc_token(p);
        if (n == 3 && doc_at(p + 1) == value)
            active = doc_at(p) == 0xc3;
        p += n ? n : 1;
    }
    if (active) code[0] = code[2] = 0xc4;
    code[1] = value;
    insert(code, sizeof(code));
}

static void block_copy(bool cut)
{
    Pos start, end;
    if (!blocked) return;
    start = mark < cursor ? mark : cursor;
    end = mark > cursor ? mark : cursor;
    if (!doc_copy_block(start, end)) {
        message("Block exceeds clipboard capacity");
        return;
    }
    clip_len = (unsigned)(end - start);
    if (cut && !doc_readonly) {
        doc_delete(start, end);
        cursor = start;
    }
    blocked = false;
}

static void vertical(signed char delta)
{
    unsigned char row = locate_row(cursor);
    unsigned char column = column_at(row, cursor);
    Pos next;
    unsigned n;
    if (delta < 0 && !row) {
        if (!line_start[0]) return;
        anchor_at(doc_previous(line_start[0]));
    } else if (delta > 0 && row == edit_rows() - 1) {
        if (!below_view(line_start[edit_rows()], edit_rows())) return;
        scroll_down(edit_rows());
        row = locate_row(cursor) + 1;
    } else {
        row += delta;
    }
    cursor = line_start[row];
    while (cursor < line_start[row + 1]) {
        n = doc_token(cursor);
        next = cursor + (n ? n : 1);
        if (next > line_start[row + 1] ||
            (next == line_start[row + 1] && (next < doc_size() ||
                hard_break(doc_at(cursor)))) ||
            column_at(row, next) > column) break;
        cursor = next;
    }
}

static unsigned char editor_key(void)
{
    unsigned started = ticks();
    unsigned char key;
    char notice[40];
    for (;;) {
        key = cbm_k_getin();
        if (key) return key;
        if (doc_recovery_pending && (unsigned)(ticks() - started) >= 15u * 60u) {
            message(" Saving recovery copy...");
            if (doc_save_recovery(recovery_name)) {
                strcpy(notice, " Recovery saved: ");
                strcat(notice, recovery_name);
                message(notice);
            } else {
                message(" Recovery save failed. F10 saves manually.");
            }
            started = ticks();
        }
    }
}

int main(void)
{
    static const unsigned char tab[] = {0xc1, 2, 0, 0, 0, 0, 0, 0, 0xc1};
    unsigned char key, mod, repaint, first;
    unsigned n;
    screen_setup();
    doc_init(bank_count());
    restore();
    show_position();

    while (running) {
        key = editor_key();
        mod = modifiers();
        cursor_off();
        first = locate_row(cursor);
        repaint = blocked ? 1 : 0;
        if (key != CH_F2) last_match_valid = false;
        switch (key) {
            case CH_F11:
                if (mod & 4) {
                    if (clip_len) {
                        if (doc_paste_block(cursor, clip_len)) cursor += clip_len;
                        else message("Cannot paste block");
                    }
                    repaint = 1;
                    break;
                }
                /* Fall through to Reveal Codes. */
            case CH_F3:
                if (key == CH_F11 || (mod & 2)) {
                    reveal = !reveal;
                    restore();
                } else commands();
                break;
            case CH_F5:
                if (mod & 4) text_out();
                else list_files();
                break;
            case CH_F6: attribute(12); repaint = 1; break;
            case CH_F8: attribute(14); repaint = 1; break;
            case CH_F10:
                if (mod & 1) retrieve_prompt();
                else save();
                break;
            case CH_F7:
                if (mod & 1) output_menu(false);
                else request_exit();
                break;
            case CH_F1:
                if (mod & 1) output_menu(true);
                else if (blocked) { blocked = false; first = 0; repaint = 1; }
                break;
            case ESC: if (blocked) { blocked = false; first = 0; repaint = 1; } message(""); break;
            case CH_F2:
                if (search((mod & 1) != 0, (mod & 2) != 0)) {
                    first = 0;
                    repaint = 1;
                }
                break;
            case CH_F4:
                if (mod & 2) {
                    blocked = !blocked;
                    mark = cursor;
                } else insert(tab, sizeof(tab));
                repaint = 1;
                break;
            case CH_F12: blocked = !blocked; mark = cursor; repaint = 1; break;
            case CH_CURS_LEFT: cursor = doc_previous(cursor); break;
            case CH_CURS_RIGHT:
                if (cursor < doc_size()) {
                    n = doc_token(cursor);
                    cursor += n ? n : 1;
                }
                break;
            case CH_CURS_UP:
                if (mod & 4) cursor = 0;
                else vertical(-1);
                break;
            case CH_CURS_DOWN:
                if (mod & 4) cursor = line_start[edit_rows()];
                else vertical(1);
                break;
            case CH_HOME: cursor = line_start[first]; break;
            case CH_DEL:
                if (cursor && !doc_readonly) {
                    n = (unsigned)(cursor - doc_previous(cursor));
                    doc_delete(cursor - n, cursor);
                    cursor -= n;
                    repaint = 1;
                }
                break;
            case CH_ENTER:
                key = mod & 4 ? 12 : 10;
                insert(&key, 1);
                repaint = 1;
                break;
            case TAB: insert(tab, sizeof(tab)); repaint = 1; break;
            case 3: if (blocked) block_copy(false); repaint = 1; break;
            case 24: if (blocked) block_copy(true); first = 0; repaint = 1; break;
            default:
                if (key >= 32 && key <= 126) {
                    if (append_visible(key, first)) continue;
                    insert(&key, 1);
                    repaint = 1;
                }
                break;
        }
        if (repaint) {
            if (cursor < line_start[0]) anchor_at(cursor);
            else render_from(blocked || !first ? 0 : first - 1);
        }
        if (running) {
            status();
            show_position();
        }
    }
    cbm_k_bsout(0x93);
    return 0;
}
