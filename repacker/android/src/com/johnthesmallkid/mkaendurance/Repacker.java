package com.johnthesmallkid.mkaendurance;

import java.io.BufferedInputStream;
import java.io.DataInputStream;
import java.io.EOFException;
import java.io.FilterInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.channels.FileChannel;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import org.tukaani.xz.XZInputStream;

public final class Repacker {
    static final int SECTOR = 2048, CHUNK = 1 << 20;
    static final long DVD5_SECTORS = 2295104;
    static final String DAMAGED = "The patch in this app is damaged. Download it again.";

    public static final class Problem extends IOException {
        Problem(String text) { super(text); }
    }

    public interface Patch { InputStream open() throws IOException; }
    public interface Progress { void show(String what, long done, long total); }

    static final class GameFile {
        String path;
        long record, extent, size;
    }

    static final class Entry {
        String name;
        long sourceSize, targetSize, opsSize;
        byte[] sourceMd5 = new byte[16], targetMd5 = new byte[16];
    }

    private final FileChannel in, outRead, outWrite;
    private final Patch patch;
    private final Progress progress;
    private final List<GameFile> files = new ArrayList<>();
    private final List<long[]> fixed = new ArrayList<>();
    private long volume;

    public Repacker(FileChannel in, FileChannel outRead, FileChannel outWrite, Patch patch, Progress progress) {
        this.in = in;
        this.outRead = outRead;
        this.outWrite = outWrite;
        this.patch = patch;
        this.progress = progress;
    }

    static long sectorsFor(long size) { return (size + SECTOR - 1) / SECTOR; }

    static ByteBuffer read(FileChannel f, long at, int size) throws IOException {
        ByteBuffer b = ByteBuffer.allocate(size).order(ByteOrder.LITTLE_ENDIAN);
        while (b.hasRemaining()) {
            if (f.read(b, at + b.position()) <= 0) throw new Problem("That file isn't a whole disc image.");
        }
        b.flip();
        return b;
    }

    private void write(byte[] data, int size, long at) throws IOException {
        ByteBuffer b = ByteBuffer.wrap(data, 0, size);
        while (b.hasRemaining()) at += outWrite.write(b, at);
    }

    private void writeBoth(long value, long at) throws IOException {
        ByteBuffer b = ByteBuffer.allocate(8);
        b.order(ByteOrder.LITTLE_ENDIAN).putInt((int) value).order(ByteOrder.BIG_ENDIAN).putInt((int) value);
        write(b.array(), 8, at);
    }

    static long unsigned(ByteBuffer b, int at) { return b.getInt(at) & 0xFFFFFFFFL; }

    static void list(FileChannel f, List<GameFile> files, List<long[]> directories) throws IOException {
        ByteBuffer d = read(f, 16L * SECTOR, SECTOR);
        byte[] magic = new byte[5];
        for (int i = 0; i < 5; i++) magic[i] = d.get(1 + i);
        if (!new String(magic, "ISO-8859-1").equals("CD001")) throw new Problem("That file isn't a disc image.");
        walk(f, unsigned(d, 158), unsigned(d, 166), "", files, directories);
    }

    static void walk(FileChannel f, long extent, long size, String path, List<GameFile> files,
                     List<long[]> directories) throws IOException {
        if (size > 1 << 24 || path.length() > 200) throw new Problem("That disc image is damaged.");
        directories.add(new long[] { extent, extent + sectorsFor(size) });
        ByteBuffer d = read(f, extent * SECTOR, (int) sectorsFor(size) * SECTOR);
        for (int p = 0; p < d.limit(); ) {
            int length = d.get(p) & 0xFF;
            if (length == 0) {
                p = (p / SECTOR + 1) * SECTOR;
                continue;
            }
            int nameLength = length < 34 || p + length > d.limit() ? 255 : d.get(p + 32) & 0xFF;
            if (33 + nameLength > length) throw new Problem("That disc image is damaged.");
            byte[] raw = Arrays.copyOfRange(d.array(), p + 33, p + 33 + nameLength);
            if (nameLength != 1 || raw[0] > 1) {
                String full = path + "/" + new String(raw, "ISO-8859-1").split(";")[0];
                if ((d.get(p + 25) & 2) != 0) {
                    walk(f, unsigned(d, p + 2), unsigned(d, p + 10), full, files, directories);
                } else {
                    GameFile info = new GameFile();
                    info.path = full;
                    info.record = extent * SECTOR + p;
                    info.extent = unsigned(d, p + 2);
                    info.size = unsigned(d, p + 10);
                    files.add(info);
                }
            }
            p += length;
        }
    }

    static GameFile find(List<GameFile> files, String name) throws IOException {
        for (GameFile info : files) {
            if (info.path.equalsIgnoreCase("/" + name)) return info;
        }
        throw new Problem(name + " isn't on this disc image.");
    }

    static long number(DataInputStream d) throws IOException { return Long.reverseBytes(d.readLong()); }

    static Entry entry(DataInputStream d) throws IOException {
        Entry e = new Entry();
        byte[] name = new byte[Short.reverseBytes(d.readShort()) & 0xFFFF];
        d.readFully(name);
        e.name = new String(name, "UTF-8");
        e.sourceSize = number(d);
        d.readFully(e.sourceMd5);
        e.targetSize = number(d);
        d.readFully(e.targetMd5);
        e.opsSize = number(d);
        return e;
    }

    static void skip(InputStream s, long count) throws IOException {
        while (count > 0) {
            long n = s.skip(count);
            if (n <= 0) {
                if (s.read() < 0) throw new Problem(DAMAGED);
                n = 1;
            }
            count -= n;
        }
    }

    private DataInputStream openPatch(int[] count) throws IOException {
        DataInputStream d = new DataInputStream(new BufferedInputStream(patch.open(), 1 << 16));
        byte[] magic = new byte[8];
        d.readFully(magic);
        if (!new String(magic, "ISO-8859-1").equals("MKAEPAT1")) {
            d.close();
            throw new Problem(DAMAGED);
        }
        count[0] = Integer.reverseBytes(d.readInt());
        return d;
    }

    private static MessageDigest md5() {
        try {
            return MessageDigest.getInstance("MD5");
        } catch (java.security.NoSuchAlgorithmException error) {
            throw new IllegalStateException(error);
        }
    }

    public void run() throws IOException {
        List<GameFile> originals = new ArrayList<>();
        List<Entry> entries = new ArrayList<>();
        List<GameFile> sources = new ArrayList<>();
        list(in, originals, new ArrayList<long[]>());
        int[] count = new int[1];
        try (DataInputStream d = openPatch(count)) {
            for (int i = 0; i < count[0]; i++) {
                Entry e = entry(d);
                skip(d, e.opsSize);
                entries.add(e);
            }
        }
        byte[] buffer = new byte[CHUNK];
        for (Entry e : entries) {
            GameFile info = find(originals, e.name);
            MessageDigest digest = md5();
            if (info.size == e.sourceSize) copy(in, info.extent * SECTOR, info.size, -1, digest, "Checking " + e.name, buffer);
            if (!Arrays.equals(digest.digest(), e.sourceMd5))
                throw new Problem(e.name + " on this image isn't the one the mod needs. Use an unmodified NTSC-U copy of "
                                  + "Mortal Kombat: Armageddon (SLUS-21410).");
            sources.add(info);
        }

        outWrite.truncate(0);
        copy(in, 0, in.size(), 0, null, "Copying the disc image", buffer);

        list(outRead, files, fixed);
        long first = Long.MAX_VALUE;
        for (GameFile info : files) first = Math.min(first, info.extent);
        fixed.add(new long[] { 0, first });
        volume = unsigned(read(outRead, 16L * SECTOR + 80, 4), 0);

        try (DataInputStream d = openPatch(count)) {
            for (int i = 0; i < count[0]; i++) {
                Entry e = entry(d);
                put(e, sources.get(i), new Part(d, e.opsSize), buffer);
            }
        }
        long end = volume;
        for (long[] used : used(null)) end = Math.max(end, used[1]);
        if (end > DVD5_SECTORS)
            throw new Problem("The new image would be too big for a single layer DVD. This disc image isn't one the mod knows how to lay out.");
        outWrite.truncate(end * SECTOR);
        writeBoth(end, 16L * SECTOR + 80);
        outWrite.force(true);
    }

    private void copy(FileChannel from, long at, long size, long to, MessageDigest digest, String what, byte[] buffer)
            throws IOException {
        for (long done = 0; done < size; ) {
            int n = from.read(ByteBuffer.wrap(buffer, 0, (int) Math.min(CHUNK, size - done)), at + done);
            if (n <= 0) throw new Problem("That file isn't a whole disc image.");
            if (digest != null) digest.update(buffer, 0, n);
            if (to >= 0) write(buffer, n, to + done);
            done += n;
            if (what != null) progress.show(what, done, size);
        }
    }

    private List<long[]> used(GameFile skip) {
        List<long[]> all = new ArrayList<>(fixed);
        for (GameFile info : files) {
            if (info != skip && info.size > 0) all.add(new long[] { info.extent, info.extent + sectorsFor(info.size) });
        }
        all.sort((a, b) -> a[0] != b[0] ? Long.compare(a[0], b[0]) : Long.compare(a[1], b[1]));
        return all;
    }

    private long place(long needed, GameFile skip) {
        long position = 0;
        for (long[] used : used(skip)) {
            if (used[0] - position >= needed) return position;
            position = Math.max(position, used[1]);
        }
        return volume - position >= needed ? position : Math.max(position, volume);
    }

    private void update(GameFile info, long extent, long size) throws IOException {
        writeBoth(extent, info.record + 2);
        writeBoth(size, info.record + 10);
        info.extent = extent;
        info.size = size;
    }

    private void put(Entry e, GameFile source, InputStream ops, byte[] buffer) throws IOException {
        GameFile target = find(files, e.name);
        long needed = sectorsFor(e.targetSize), total = 0, place = target.extent;
        List<GameFile> inTheWay = new ArrayList<>();
        for (GameFile info : files) {
            if (info != target && info.size > 0 && target.extent < info.extent && info.extent < target.extent + needed) {
                inTheWay.add(info);
                total += info.size;
            }
        }
        if (needed > sectorsFor(target.size) && total > e.targetSize) {
            place = place(needed, target);
        } else {
            target.size = e.targetSize;
            for (GameFile neighbour : inTheWay) {
                long free = place(sectorsFor(neighbour.size), neighbour);
                copy(outRead, neighbour.extent * SECTOR, sectorsFor(neighbour.size) * SECTOR, free * SECTOR, null, null, buffer);
                update(neighbour, free, neighbour.size);
            }
        }
        build(e, source, ops, place * SECTOR, buffer);
        update(target, place, e.targetSize);
    }

    private void build(Entry e, GameFile source, InputStream packed, long at, byte[] buffer) throws IOException {
        MessageDigest digest = md5();
        long written = 0;
        DataInputStream ops = new DataInputStream(new BufferedInputStream(new XZInputStream(packed), 1 << 16));
        for (int kind; (kind = ops.read()) >= 0; ) {
            long offset = kind == 0 ? number(ops) : 0, length = number(ops);
            if (kind > 1 || length < 0 || length > e.targetSize - written || offset < 0 ||
                    kind == 0 && offset > source.size - length) throw new Problem(DAMAGED);
            while (length > 0) {
                int n = (int) Math.min(CHUNK, length);
                if (kind == 1) {
                    ops.readFully(buffer, 0, n);
                } else {
                    n = in.read(ByteBuffer.wrap(buffer, 0, n), source.extent * SECTOR + offset);
                    if (n <= 0) throw new Problem("That file isn't a whole disc image.");
                    offset += n;
                }
                digest.update(buffer, 0, n);
                write(buffer, n, at + written);
                written += n;
                length -= n;
                progress.show("Building " + e.name, written, e.targetSize);
            }
        }
        if (written != e.targetSize || !Arrays.equals(digest.digest(), e.targetMd5)) throw new Problem(DAMAGED);
        write(new byte[SECTOR], (int) (sectorsFor(written) * SECTOR - written), at + written);
    }

    private static final class Part extends FilterInputStream {
        private long left;

        Part(InputStream from, long size) {
            super(from);
            left = size;
        }

        @Override public int read() throws IOException {
            if (left == 0) return -1;
            int value = in.read();
            if (value < 0) throw new EOFException();
            left--;
            return value;
        }

        @Override public int read(byte[] to, int at, int size) throws IOException {
            if (left == 0) return -1;
            int n = in.read(to, at, (int) Math.min(size, left));
            if (n < 0) throw new EOFException();
            left -= n;
            return n;
        }

        @Override public void close() { }
    }
}
