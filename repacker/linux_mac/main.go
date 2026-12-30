package main

import (
	"bufio"
	"bytes"
	"crypto/md5"
	_ "embed"
	"encoding/binary"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"sort"
	"strings"

	"github.com/ulikunitz/xz"
)

const (
	title       = "MKA Endurance Repacker"
	patchName   = "MKA_Endurance.patch"
	outName     = "SLUS_214.10.MKA Endurance V1.7.iso"
	sector      = 2048
	chunk       = 4 << 20
	dvd5Sectors = 2295104
)

var little = binary.LittleEndian

//go:embed texts.json
var textsFile []byte

var texts map[string]map[string]string
var codes = []string{"en", "es", "de", "fr", "it", "pt"}
var language = "en"

func text(key string, names ...any) string { return fmt.Sprintf(texts[language][key], names...) }

func problem(key string, names ...any) error { return errors.New(text(key, names...)) }

func systemLanguage() string {
	if runtime.GOOS == "darwin" {
		if list, ok := output("defaults", "read", "-g", "AppleLanguages"); ok {
			list = strings.TrimLeft(list, "( \n\"")
			return strings.ToLower(list[:min(len(list), 2)])
		}
	}
	for _, name := range []string{"LC_ALL", "LC_MESSAGES", "LANG"} {
		if value := os.Getenv(name); value != "" {
			return strings.ToLower(value[:min(len(value), 2)])
		}
	}
	return "en"
}

func useLanguage(code string) {
	if texts[code] != nil {
		language = code
	}
}

func askLanguage() {
	for i, code := range codes {
		fmt.Printf("%d. %s\n", i+1, texts[code]["language"])
	}
	fmt.Printf("[Enter = %s] > ", text("language"))
	line, _ := stdin.ReadString('\n')
	for i, code := range codes {
		if strings.TrimSpace(line) == fmt.Sprint(i+1) {
			language = code
		}
	}
	fmt.Println()
}

type gameFile struct {
	path         string
	record       int64
	extent, size int64
}

type entry struct {
	name                   string
	sourceSize, targetSize int64
	sourceMD5, targetMD5   [16]byte
	opsAt, opsSize         int64
}

type span struct{ start, stop int64 }

func sectorsFor(size int64) int64 { return (size + sector - 1) / sector }

func bothEndian(value int64) []byte {
	b := make([]byte, 8)
	little.PutUint32(b, uint32(value))
	binary.BigEndian.PutUint32(b[4:], uint32(value))
	return b
}

func readAt(f io.ReaderAt, at, size int64) ([]byte, error) {
	b := make([]byte, size)
	_, err := f.ReadAt(b, at)
	if err == io.EOF {
		err = problem("not_whole")
	}
	return b, err
}

func rootDirectory(f io.ReaderAt) (extent, size int64, err error) {
	d, err := readAt(f, 16*sector, sector)
	if err != nil {
		return
	}
	if string(d[1:6]) != "CD001" {
		return 0, 0, problem("not_an_image")
	}
	return int64(little.Uint32(d[158:])), int64(little.Uint32(d[166:])), nil
}

func walk(f io.ReaderAt, extent, size int64, path string, files *[]*gameFile, dirs *[]span) error {
	*dirs = append(*dirs, span{extent, extent + sectorsFor(size)})
	d, err := readAt(f, extent*sector, sectorsFor(size)*sector)
	if err != nil {
		return err
	}
	for p := 0; p < len(d); {
		length := int(d[p])
		if length == 0 {
			p = (p/sector + 1) * sector
			continue
		}
		if length < 34 || p+length > len(d) || 33+int(d[p+32]) > length {
			return problem("image_damaged")
		}
		at, n := int64(little.Uint32(d[p+2:])), int64(little.Uint32(d[p+10:]))
		name := string(d[p+33 : p+33+int(d[p+32])])
		if name != "\x00" && name != "\x01" {
			full := path + "/" + strings.Split(name, ";")[0]
			if d[p+25]&2 != 0 {
				if len(path) > 200 {
					return problem("image_damaged")
				}
				if err := walk(f, at, n, full, files, dirs); err != nil {
					return err
				}
			} else {
				*files = append(*files, &gameFile{full, extent*sector + int64(p), at, n})
			}
		}
		p += length
	}
	return nil
}

func listFiles(f io.ReaderAt) (files []*gameFile, dirs []span, err error) {
	extent, size, err := rootDirectory(f)
	if err == nil {
		err = walk(f, extent, size, "", &files, &dirs)
	}
	return
}

func findFile(files []*gameFile, name string) (*gameFile, error) {
	for _, info := range files {
		if strings.EqualFold(info.path, "/"+name) {
			return info, nil
		}
	}
	return nil, problem("not_on_image", name)
}

func readPatch(f *os.File) ([]entry, error) {
	bad := problem("patch_damaged")
	head := make([]byte, 12)
	if _, err := f.ReadAt(head, 0); err != nil || string(head[:8]) != "MKAEPAT1" {
		return nil, bad
	}
	at := int64(12)
	var entries []entry
	for i := little.Uint32(head[8:]); i > 0; i-- {
		b := make([]byte, 2)
		if _, err := f.ReadAt(b, at); err != nil {
			return nil, bad
		}
		n := int64(little.Uint16(b))
		b = make([]byte, n+56)
		if _, err := f.ReadAt(b, at+2); err != nil {
			return nil, bad
		}
		e := entry{name: string(b[:n])}
		b = b[n:]
		e.sourceSize, e.targetSize = int64(little.Uint64(b)), int64(little.Uint64(b[24:]))
		copy(e.sourceMD5[:], b[8:])
		copy(e.targetMD5[:], b[32:])
		e.opsSize, e.opsAt = int64(little.Uint64(b[48:])), at+2+n+56
		at = e.opsAt + e.opsSize
		entries = append(entries, e)
	}
	return entries, nil
}

type counter struct {
	label       string
	done, total int64
	shown       int64
}

func (c *counter) add(n int64) {
	c.done += n
	if percent := c.done * 100 / max(c.total, 1); percent != c.shown {
		c.shown = percent
		fmt.Printf("\r%s %d%%   ", c.label, percent)
	}
}

func newCounter(label string, total int64) *counter {
	fmt.Printf("\r%s 0%%   ", label)
	return &counter{label: label, total: total}
}

func (c *counter) Write(b []byte) (int, error) { c.add(int64(len(b))); return len(b), nil }

func build(in io.ReaderAt, source gameFile, patch *os.File, e entry, out io.WriterAt, place int64) error {
	ops, err := xz.NewReader(bufio.NewReaderSize(io.NewSectionReader(patch, e.opsAt, e.opsSize), 1<<20))
	if err != nil {
		return err
	}
	digest := md5.New()
	to := bufio.NewWriterSize(io.NewOffsetWriter(out, place*sector), chunk)
	w := io.MultiWriter(to, digest, newCounter(text("building", e.name), e.targetSize))
	buffer := make([]byte, chunk)
	damaged := problem("patch_damaged")
	written := int64(0)
	head := make([]byte, 17)
	for {
		if _, err := io.ReadFull(ops, head[:9]); err == io.EOF {
			break
		} else if err != nil {
			return damaged
		}
		var from io.Reader = ops
		length := int64(little.Uint64(head[1:]))
		if head[0] == 0 {
			if _, err := io.ReadFull(ops, head[9:]); err != nil {
				return damaged
			}
			offset := length
			length = int64(little.Uint64(head[9:]))
			if offset < 0 || length < 0 || offset > source.size-length {
				return damaged
			}
			from = io.NewSectionReader(in, source.extent*sector+offset, length)
		} else if head[0] != 1 {
			return damaged
		}
		if length < 0 || length > e.targetSize-written {
			return damaged
		}
		if n, err := io.CopyBuffer(w, io.LimitReader(from, length), buffer); err != nil {
			return err
		} else if n != length {
			return damaged
		}
		written += length
	}
	fmt.Println()
	if written != e.targetSize || !bytes.Equal(digest.Sum(nil), e.targetMD5[:]) {
		return problem("patch_damaged")
	}
	if _, err := to.Write(make([]byte, sectorsFor(written)*sector-written)); err != nil {
		return err
	}
	return to.Flush()
}

type space struct {
	files  []*gameFile
	fixed  []span
	volume int64
}

func (s *space) used(skip *gameFile) []span {
	all := append([]span{}, s.fixed...)
	for _, info := range s.files {
		if info != skip && info.size > 0 {
			all = append(all, span{info.extent, info.extent + sectorsFor(info.size)})
		}
	}
	sort.Slice(all, func(a, b int) bool {
		return all[a].start < all[b].start || all[a].start == all[b].start && all[a].stop < all[b].stop
	})
	return all
}

func (s *space) find(needed int64, skip *gameFile) int64 {
	position := int64(0)
	for _, u := range s.used(skip) {
		if u.start-position >= needed {
			return position
		}
		position = max(position, u.stop)
	}
	if s.volume-position >= needed {
		return position
	}
	return max(position, s.volume)
}

func (s *space) end() int64 {
	end := s.volume
	for _, u := range s.used(nil) {
		end = max(end, u.stop)
	}
	return end
}

func updateRecord(iso *os.File, info *gameFile, extent, size int64) error {
	_, err := iso.WriteAt(bothEndian(extent), info.record+2)
	if err == nil {
		_, err = iso.WriteAt(bothEndian(size), info.record+10)
	}
	info.extent, info.size = extent, size
	return err
}

func moveFile(iso *os.File, info *gameFile, place int64) error {
	buffer := make([]byte, chunk)
	for at, end := int64(0), sectorsFor(info.size)*sector; at < end; {
		n := min(chunk, end-at)
		if _, err := iso.ReadAt(buffer[:n], info.extent*sector+at); err != nil {
			return err
		}
		if _, err := iso.WriteAt(buffer[:n], place*sector+at); err != nil {
			return err
		}
		at += n
	}
	return updateRecord(iso, info, place, info.size)
}

func putMod(in *os.File, sources []gameFile, patch *os.File, entries []entry, iso *os.File) error {
	files, dirs, err := listFiles(iso)
	if err != nil {
		return err
	}
	b, err := readAt(iso, 16*sector+80, 4)
	if err != nil {
		return err
	}
	first := files[0].extent
	for _, info := range files {
		first = min(first, info.extent)
	}
	s := &space{files, append([]span{{0, first}}, dirs...), int64(little.Uint32(b))}

	for i, e := range entries {
		target, err := findFile(files, e.name)
		if err != nil {
			return err
		}
		needed := sectorsFor(e.targetSize)
		var inTheWay []*gameFile
		total := int64(0)
		for _, info := range files {
			if info != target && info.size > 0 && target.extent < info.extent && info.extent < target.extent+needed {
				inTheWay = append(inTheWay, info)
				total += info.size
			}
		}
		place := target.extent
		if needed > sectorsFor(target.size) && total > e.targetSize {
			place = s.find(needed, target)
		} else {
			target.size = e.targetSize
			for _, neighbour := range inTheWay {
				if err := moveFile(iso, neighbour, s.find(sectorsFor(neighbour.size), neighbour)); err != nil {
					return err
				}
			}
		}
		if err := build(in, sources[i], patch, e, iso, place); err != nil {
			return err
		}
		if err := updateRecord(iso, target, place, e.targetSize); err != nil {
			return err
		}
	}
	end := s.end()
	if end > dvd5Sectors {
		return problem("too_big")
	}
	if err := iso.Truncate(end * sector); err != nil {
		return err
	}
	_, err = iso.WriteAt(bothEndian(end), 16*sector+80)
	return err
}

func repack(inPath, outPath, patchPath string) (err error) {
	patch, err := os.Open(patchPath)
	if err != nil {
		return problem("patch_missing", patchName)
	}
	defer patch.Close()
	entries, err := readPatch(patch)
	if err != nil {
		return err
	}
	in, err := os.Open(inPath)
	if err != nil {
		return err
	}
	defer in.Close()
	inInfo, err := in.Stat()
	if err != nil {
		return err
	}
	if outInfo, e := os.Stat(outPath); e == nil && os.SameFile(inInfo, outInfo) {
		return problem("same_file")
	}
	files, _, err := listFiles(in)
	if err != nil {
		return err
	}
	var sources []gameFile
	for _, e := range entries {
		info, err := findFile(files, e.name)
		if err != nil {
			return err
		}
		digest := md5.New()
		if info.size == e.sourceSize {
			c := newCounter(text("checking", e.name), info.size)
			if _, err := io.CopyBuffer(io.MultiWriter(digest, c), io.NewSectionReader(in, info.extent*sector, info.size), make([]byte, chunk)); err != nil {
				return err
			}
			fmt.Println()
		}
		if !bytes.Equal(digest.Sum(nil), e.sourceMD5[:]) {
			return problem("wrong_file", e.name)
		}
		sources = append(sources, *info)
	}

	out, err := os.OpenFile(outPath, os.O_RDWR|os.O_CREATE|os.O_TRUNC, 0o644)
	if err != nil {
		return err
	}
	defer func() {
		if e := out.Close(); err == nil {
			err = e
		}
		if err != nil {
			os.Remove(outPath)
		}
	}()
	c := newCounter(text("copying"), inInfo.Size())
	if _, err = io.CopyBuffer(io.MultiWriter(out, c), io.NewSectionReader(in, 0, inInfo.Size()), make([]byte, chunk)); err != nil {
		return err
	}
	fmt.Println()
	return putMod(in, sources, patch, entries, out)
}

func output(name string, args ...string) (string, bool) {
	b, err := exec.Command(name, args...).Output()
	return strings.TrimSpace(string(b)), err == nil
}

func has(name string) bool { _, err := exec.LookPath(name); return err == nil }

var stdin = bufio.NewReader(os.Stdin)

func ask(question string) string {
	fmt.Print(question + "\n> ")
	line, _ := stdin.ReadString('\n')
	line = strings.Trim(strings.TrimSpace(line), `"'`)
	return strings.ReplaceAll(line, `\ `, " ")
}

func pickIn() string {
	what := text("your_image")
	screen := os.Getenv("DISPLAY") != "" || os.Getenv("WAYLAND_DISPLAY") != ""
	var path string
	var ok bool
	switch {
	case runtime.GOOS == "darwin":
		path, ok = output("osascript", "-e", `POSIX path of (choose file with prompt "`+what+`")`)
	case screen && has("zenity"):
		path, ok = output("zenity", "--file-selection", "--title="+what)
	case screen && has("kdialog"):
		path, ok = output("kdialog", "--title", what, "--getopenfilename", ".", "*.iso")
	}
	if ok {
		return path
	}
	return ask(what + "\n" + text("type_path"))
}

func pickOut(folder string) string {
	what := text("save_as")
	screen := os.Getenv("DISPLAY") != "" || os.Getenv("WAYLAND_DISPLAY") != ""
	usual := filepath.Join(folder, outName)
	var path string
	var ok bool
	switch {
	case runtime.GOOS == "darwin":
		path, ok = output("osascript", "-e", `POSIX path of (choose file name with prompt "`+what+`" default name "`+outName+`")`)
	case screen && has("zenity"):
		path, ok = output("zenity", "--file-selection", "--save", "--confirm-overwrite", "--title="+what, "--filename="+usual)
	case screen && has("kdialog"):
		path, ok = output("kdialog", "--title", what, "--getsavefilename", usual, "*.iso")
	}
	if ok {
		if !strings.HasSuffix(strings.ToLower(path), ".iso") {
			path += ".iso"
		}
		return path
	}
	if path = ask(what + "\n" + text("enter_for", "\n"+usual)); path == "" {
		if _, err := os.Stat(usual); err == nil {
			fmt.Println(text("already_there"))
			return ""
		}
		return usual
	}
	return path
}

func main() {
	if err := json.Unmarshal(textsFile, &texts); err != nil {
		panic(err)
	}
	useLanguage(systemLanguage())
	fmt.Println(title)
	exe, err := os.Executable()
	if err == nil {
		exe, err = filepath.EvalSymlinks(exe)
	}
	if err != nil {
		exe = os.Args[0]
	}
	patch := filepath.Join(filepath.Dir(exe), patchName)
	asked := len(os.Args) != 3
	var in, out string
	if !asked {
		in, out = os.Args[1], os.Args[2]
	} else {
		askLanguage()
		if in = pickIn(); in != "" {
			out = pickOut(filepath.Dir(in))
		}
	}
	err = problem("nothing_picked")
	if in != "" && out != "" {
		err = repack(in, out, patch)
	}
	if err != nil {
		fmt.Println("\n"+text("stopped"), err)
	} else {
		fmt.Println(text("all_done") + "\n" + out)
	}
	if asked {
		fmt.Print(text("enter_to_close"))
		stdin.ReadString('\n')
	}
	if err != nil {
		os.Exit(1)
	}
}
