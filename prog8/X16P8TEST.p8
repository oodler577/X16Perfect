%encoding iso
%zeropage basicsafe
%import textio
%import diskio
%import buffer

main {
    uword io = memory("disk-buffer", buffer.BLOCK, 1)

    sub load(str name) -> bool {
        buffer.clear()
        if not diskio.f_open(name)
            return false
        uword count = diskio.f_read(io, buffer.BLOCK)
        while count != 0 {
            if not buffer.insert(buffer.size, io, count) {
                diskio.f_close()
                return false
            }
            count = diskio.f_read(io, buffer.BLOCK)
        }
        diskio.f_close()
        return true
    }

    sub save_new(str name) -> bool {
        if not diskio.f_open_w(name)
            return false
        bool ok = true
        long offset = 0
        while ok and offset < buffer.size {
            uword count = buffer.copy_out(offset, buffer.BLOCK, io)
            ok = count != 0 and diskio.f_write(io, count)
            offset += count
        }
        diskio.f_close_w()
        return ok
    }

    sub edit_wpd() -> bool {
        if not load("INPUT.WPD") or buffer.size <= 8193
            return false
        void buffer.copy_out(0, 4, io)
        if @(io) != $ff or @(io+1) != $57 or @(io+2) != $50 or @(io+3) != $43
            return false

        ; Exercise the gap in both directions. The first move starts with the
        ; gap at the end of a freshly loaded file.
        uword started = cbm.RDTIM16()
        buffer.move_gap(0)
        uword far_ticks = cbm.RDTIM16() - started
        started = cbm.RDTIM16()
        buffer.move_gap(64)
        uword near_ticks = cbm.RDTIM16() - started
        txt.print("FAR TICKS ")
        txt.print_uw(far_ticks)
        txt.nl()
        txt.print("NEAR TICKS ")
        txt.print_uw(near_ticks)
        txt.nl()

        str insertion = "P8!"
        if not buffer.insert(8191, &insertion, 3)
            return false
        return save_new("OUTPUT.WPD")
    }

    sub edit_text(str source, str destination, ubyte replacement) -> bool {
        if not load(source) or buffer.size <= 8192
            return false
        ; Move the gap before this edit to exercise reads on both sides.
        buffer.move_gap(4095)
        if not buffer.overwrite(8191, replacement)
            return false
        return save_new(destination)
    }

    sub start() {
        txt.iso()
        buffer.init()
        if edit_wpd()
            and edit_text("INPUT.PET", "OUTPUT.PET", $da)
            and edit_text("INPUT.ISO", "OUTPUT.ISO", $e9) {
            txt.print("PROG8 STORAGE PASS\n")
        } else {
            txt.print("PROG8 STORAGE FAILED\n")
        }
    }
}
