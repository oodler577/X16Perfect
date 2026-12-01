; Byte gap buffer adapted from XVI2 at 2e079cb. Positions are signed
; 32-bit byte offsets, independent of the document format or screen.
%import bankram

buffer {
    const uword BLOCK = 512
    uword work = memory("gap-copy", BLOCK, 1)
    long capacity
    long size
    long gappos
    long gapsize

    sub init() {
        capacity = bankram.banks() - bankram.RESERVED
        if capacity < 0
            capacity = 0
        capacity <<= 13
        clear()
    }

    sub clear() {
        size = 0
        gappos = 0
        gapsize = capacity
    }

    sub physical(long position) -> long {
        if position < gappos
            return position
        return position + gapsize
    }

    ; Transport chunks never cross the physical bank window.
    sub read_raw(long position, uword dest, uword count) {
        uword n
        while count != 0 {
            n = min(count, 8192 - (position & $1fff) as uword)
            bankram.read(position, dest, n)
            position += n
            dest += n
            count -= n
        }
    }
    sub write_raw(long position, uword source, uword count) {
        uword n
        while count != 0 {
            n = min(count, 8192 - (position & $1fff) as uword)
            bankram.write(position, source, n)
            position += n
            source += n
            count -= n
        }
    }
    sub move_gap(long position) {
        if position < 0 or position > size
            return
        uword n
        while gappos > position {
            n = BLOCK
            if gappos - position < (BLOCK as long)
                n = (gappos - position) as uword
            read_raw(gappos-n, work, n)
            write_raw(gappos+gapsize-n, work, n)
            gappos -= n
        }
        while gappos < position {
            n = BLOCK
            if position - gappos < (BLOCK as long)
                n = (position - gappos) as uword
            read_raw(gappos+gapsize, work, n)
            write_raw(gappos, work, n)
            gappos += n
        }
    }
    sub insert(long position, uword source, uword count) -> bool {
        if (position < 0) or (position > size) or ((count as long) > gapsize)
            return false
        if count != 0 {
            move_gap(position)
            write_raw(gappos, source, count)
            gappos += count
            size += count
            gapsize -= count
        }
        return true
    }

    sub overwrite(long position, ubyte value) -> bool {
        if position < 0 or position >= size
            return false
        @(work) = value
        write_raw(physical(position), work, 1)
        return true
    }

    sub copy_out(long position, uword count, uword dest) -> uword {
        if position < 0 or position >= size
            return 0
        if (count as long) > size - position
            count = (size - position) as uword
        uword first = 0
        if position < gappos {
            first = count
            if (count as long) > gappos - position
                first = (gappos - position) as uword
            read_raw(position, dest, first)
        }
        if count > first
            read_raw(physical(position+first), dest+first, count-first)
        return count
    }
}
