// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"fmt"
	"io"
	"runtime"
	"strings"
	"testing"
	"time"
)

// repeated gives a line many times, so that a large stream needs no memory.
type repeated struct {
	line  string
	times int
	rest  string
}

func (r *repeated) Read(b []byte) (int, error) {
	n := 0
	for n < len(b) {
		if r.rest == "" {
			if r.times == 0 {
				break
			}
			r.rest, r.times = r.line, r.times-1
		}
		k := copy(b[n:], r.rest)
		r.rest, n = r.rest[k:], n+k
	}
	if n == 0 {
		return 0, io.EOF
	}
	return n, nil
}

// padded fills a line up to a size, with a field that nobody reads.
func padded(line string, size int) string {
	const field = `,"x-a":""}`
	return line[:len(line)-1] + `,"x-a":"` + strings.Repeat("a", size-len(line)+1-len(field)) + `"}`
}

func TestLimitOfLine(t *testing.T) {
	note := `{"kind":"message","level":"info","code":"a","text":"b"}`
	start, good := startOf("findings", ""), lines(startOf("findings", ""), endDone)
	want(t, "longest line", lines(start, padded(note, maxLine), endDone)+good, Options{}, "YY", "")
	want(t, "longest first line", lines(padded(start, maxLine), endDone), Options{}, "Y", "")
	want(t, "line too long", lines(start, padded(note, maxLine+1), endDone)+good, Options{}, "nY",
		"line 2: the line is longer")
	want(t, "first line too long", lines(padded(start, maxLine+1), endDone), Options{}, "n", "longer")
	want(t, "end too long", lines(start, padded(endDone, maxLine+1))+good, Options{}, "n", "a stream begins")
	want(t, "start too long behind an end", good+lines(padded(start, maxLine+1), endDone), Options{}, "Y!", "")
	want(t, "start too long in a stream", lines(start, padded(start, maxLine+1), endDone)+good, Options{}, "nY",
		"longer")
	want(t, "carriage return in a line too long", lines(start, "{"+strings.Repeat("a", maxLine)+"\ra}", endDone)+good,
		Options{}, "n", "one JSON object")
}

func TestLimitOfDepth(t *testing.T) {
	deep := func(n int, open, end string) string {
		return `{"kind":"message","level":"info","code":"a","text":"b","x-a":` + strings.Repeat(open, n-1) + "1" +
			strings.Repeat(end, n-1) + "}"
	}
	start := startOf("findings", "")
	for _, pair := range [][2]string{{"[", "]"}, {`{"a":`, "}"}} {
		want(t, "deepest line", lines(start, deep(64, pair[0], pair[1]), endDone), Options{}, "Y", "")
		want(t, "line too deep", lines(start, deep(65, pair[0], pair[1]), endDone, start, endDone), Options{}, "nY",
			"nested")
	}
	want(t, "very deep", lines(start, "{"+strings.Repeat("[", 1_000_000)+"}", endDone), Options{}, "n", "line 2")
	want(t, "very deep", lines(start, strings.Repeat(`{"a":`, 150_000)+strings.Repeat("}", 150_000), endDone),
		Options{}, "n", "nested")
}

func TestLimitsOfStream(t *testing.T) {
	if testing.Short() {
		t.Skip("reads 1 GB")
	}
	note := `{"kind":"message","level":"info","code":"a","text":"b"}` + "\n"
	start, end := startOf("findings", "")+"\n", endDone+"\n"
	read := func(line string, times int, end string) string {
		short, _ := say(t, io.MultiReader(strings.NewReader(start), &repeated{line: line, times: times},
			strings.NewReader(end+start+endDone+"\n")), Options{})
		return short
	}
	if got := read(note, maxStreamLines-2, end); got != "YY" {
		t.Error("most lines:", got)
	}
	if got := read(note, maxStreamLines-1, end); got != "nY" {
		t.Error("a line too many:", got)
	}
	// 255 lines of the greatest length, and an end that fills the rest
	big := padded(note[:len(note)-1], maxLine) + "\n"
	left := maxStreamBytes - len(start) - 255*len(big)
	if got := read(big, 255, padded(endDone, left-1)+"\n"); got != "YY" {
		t.Error("most bytes:", got)
	}
	if got := read(big, 255, padded(endDone, left)+"\n"); got != "nY" {
		t.Error("a byte too many:", got)
	}
}

func TestLimitsOfValues(t *testing.T) {
	message := func(more string) string {
		return lines(startOf("findings", ""), `{"kind":"message","level":"info","code":"a"`+more+`}`, endDone)
	}
	item := func(ranges, rows int) string {
		return message(`,"text":"a","item":{"type":"file","place":[{"at":0,"size":1}` +
			strings.Repeat(`,{"at":9007199254740991,"size":9007199254740991}`, ranges-1) +
			`],"path":"0` + strings.Repeat(".0", rows-1) + `"}`)
	}
	want(t, "longest text", message(`,"text":"`+strings.Repeat(`\ud83d\ude00`, maxText)+`"`), Options{}, "Y", "")
	want(t, "text too long", message(`,"text":"`+strings.Repeat("a", maxText+1)+`"`), Options{}, "n", "text")
	want(t, "unknown text", message(`,"text":"a","b":"`+strings.Repeat("a", maxText+1)+`"`), Options{}, "Y", "")
	want(t, "longest place and path", item(32, 128), Options{}, "Y", "")
	want(t, "place too long", item(33, 1), Options{}, "n", "33 elements")
	want(t, "path too long", item(1, 129), Options{}, "n", "path")
	want(t, "new image too large", lines(startOf("outcome", ""), `{"kind":"end","exit":"done","exit_code":0,`+
		`"new_image":{"sha256":"`+hash0+`","size":4294967297}}`), Options{}, "n", "new_image")
}

func TestLimitsOfPatches(t *testing.T) {
	change := func(times int, patch string) string {
		return changeOf("patch", `{"guid":"`+guidA+`","number":16}`,
			`,"patches":[`+strings.TrimSuffix(strings.Repeat(patch+",", times), ",")+"]")
	}
	all := func(line string, times int, more ...string) string {
		var changes []string
		for range times {
			changes = append(changes, line)
		}
		return changesOf(append(changes, more...)...)
	}
	small := `{"offset":0,"write":"00"}`
	find := func(size int) string { return `{"find":"` + strings.Repeat("0.", size) + `","write":"00"}` }
	want(t, "most patches", all(change(64, small), 64), Options{}, "Y", "")
	want(t, "a patch too many", all(change(64, small), 64, change(1, small)), Options{}, "n", "4096 patches")
	want(t, "a patch too many in a change", all(change(65, small), 1), Options{}, "n", "65 elements")
	want(t, "longest find", all(change(1, find(maxFind)), 1), Options{}, "Y", "")
	want(t, "find too long", all(change(1, find(maxFind+1)), 1), Options{}, "n", "4097 bytes")
	want(t, "most find", all(change(32, find(maxFind)), 8), Options{}, "Y", "")
	want(t, "find too many", all(change(32, find(maxFind)), 8, change(1, find(1))), Options{}, "n", "1048576 bytes")
}

// The time must not grow with the square of the size: with it this would take minutes.
func TestManyOfAll(t *testing.T) {
	const many = 100_000
	start := startOf("findings", "")
	fields := make([]string, many)
	for i := range fields {
		fields[i] = fmt.Sprintf(`"%d":0`, i)
	}
	want(t, "many fields", lines(start, `{"kind":"message","level":"info","code":"a","text":"b",`+
		strings.Join(fields[:many/2], ",")+"}", endDone), Options{}, "Y", "")
	want(t, "many values", lines(start, `{"kind":"message","level":"info","code":"a","text":"b","c":[`+
		strings.Repeat("0,", 500_000)+"0]}", endDone), Options{}, "Y", "")
	want(t, "many streams", strings.Repeat(lines(start, endDone), many), Options{}, strings.Repeat("Y", many), "")

	size := 10 * many
	items := make([]string, 0, many+3)
	items = append(items, strings.Replace(startOf("tree", ""), "1000", fmt.Sprint(size), 1),
		strings.ReplaceAll(rootItem, "1000", fmt.Sprint(size)))
	for i := range many {
		items = append(items, itemOf("file", fmt.Sprintf("0.%d", i), 10*i, 0, 10,
			`,"subtype":"raw","number":1,"guid":"`+guidA+`"`, 10*i, 10))
	}
	tree := readTree(t, lines(append(items, endDone)...))
	o := Options{Image: &tree.Image, Tree: tree}
	keep, point := make([]string, many), make([]string, many)
	for i := range many {
		keep[i] = changeOf("keep", `{"guid":"`+guidA+`","which":"`+fmt.Sprint(i+1)+`/100000"}`, "")
		point[i] = `{"kind":"message","level":"info","code":"a","text":"b","item":` + pointer("file", 10*i+3, 0) + `}`
	}
	changes := strings.Replace(changesOf(keep...), `"size":1000`, `"size":1000000`, 1)
	want(t, "many changes", changes, o, "Y", "")
	findings := strings.Replace(lines(append(append([]string{start}, point...), endDone)...), `"size":1000`,
		`"size":1000000`, 1)
	want(t, "many findings", findings, o, "Y", "")
}

// Names are kept, so a tree can need about as much memory as its lines have bytes, but not a multiple of that.
func TestManyLongNames(t *testing.T) {
	const many, size = 4000, 4000
	word := strings.Repeat("a", size)
	sized := func(s string) string { return strings.ReplaceAll(s, ":1000", fmt.Sprint(":", many)) }
	all := make([]string, 0, many+3)
	all = append(all, sized(startOf("tree", "")), sized(rootItem))
	for i := range many {
		all = append(all, itemOf(fmt.Sprintf("%s-%d", word, i), fmt.Sprintf("0.%d", i), i, 0, 1,
			fmt.Sprintf(`,"subtype":"%s-%d","packing":"%s-%d"`, word, i, word, i), i, 1))
	}
	input := lines(append(all, endDone)...)
	heap := func() uint64 {
		var m runtime.MemStats
		runtime.GC()
		runtime.ReadMemStats(&m)
		return m.HeapAlloc
	}
	before := heap()
	tree := readTree(t, input)
	if after := heap(); after > before+uint64(len(input))*5/4 {
		t.Errorf("the tree of a stream of %d bytes needs %d", len(input), after-before)
	}
	if last := tree.Items[many]; last.Type != fmt.Sprintf("%s-%d", word, many-1) {
		t.Errorf("the last type is %.99q", last.Type)
	}
	runtime.KeepAlive(input)
}

// What an unknown type costs must not grow with the items in it, nor with the changes that it makes unclear.
func TestUnknownTypeAroundMany(t *testing.T) {
	const many = 200_000
	sized := func(s string) string { return strings.ReplaceAll(s, ":1000", fmt.Sprint(":", many)) }
	root := strings.Replace(sized(rootItem), `"image"`, `"`+strings.Repeat("a", maxLine-1000)+`"`, 1)
	all := make([]string, 0, many+3)
	all = append(all, sized(startOf("tree", "")), root)
	for i := range many - 1 {
		all = append(all, item(fmt.Sprintf("0.%d", i), i, 0, 1, "", i, 1))
	}
	last := itemOf("kind-of-file", fmt.Sprintf("0.%d", many-1), many-1, 0, 1, `,"number":1`, many-1, 1)
	tree := readTree(t, lines(append(all, last, endDone)...))
	list, o := sized(changesOf(changeOf("keep", aFileItem, ""))), Options{Image: &tree.Image, Tree: tree}
	begin := time.Now()
	want(t, "a list", list, o, "n", "doesn't know")
	if took := time.Since(begin); took > time.Second {
		t.Error("looking through the tree once took", took)
	}
	once := tree.picks
	want(t, "more lists", list+list, o, "nn", "doesn't know")
	if tree.picks != once {
		t.Error("each list looks through the tree")
	}
}
