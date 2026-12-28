// SPDX-License-Identifier: BSD-2-Clause

// Command utef-check says for each stream of a file whether it is accepted, as tests/README.md describes it.
package main

import (
	"bufio"
	"encoding/json"
	"errors"
	"flag"
	"fmt"
	"io"
	"os"
	"strings"

	utef "github.com/LongSoft/UTEF/go"
)

const (
	exitAccepted = 0
	exitRefused  = 1
	exitWrong    = 2 // Wrong arguments, or a file that can't be read
)

const usage = "usage: utef-check [--data FILE] [--tree TREE] [--image FILE] [--list FILE] [--no-image] [--many] STREAM"

func main() {
	os.Exit(run(os.Args[1:], os.Stdout, os.Stderr))
}

// arguments are those of the command line.
type arguments struct {
	data, tree, image, list, stream string
	noImage, many                   bool
}

func run(words []string, out, errs io.Writer) int {
	args, err := parse(words)
	if err != nil {
		fmt.Fprintf(errs, "%v\n%s\n", err, usage)
		return exitWrong
	}
	held, err := hold(args)
	if err != nil {
		fmt.Fprintln(errs, err)
		return exitWrong
	}
	if args.many {
		err = checkMany(args, held, out, errs)
	} else {
		var allGood bool
		if allGood, err = check(args.stream, args.data, held, out); err == nil && !allGood {
			return exitRefused
		}
	}
	if err != nil {
		fmt.Fprintln(errs, err)
		return exitWrong
	}
	return exitAccepted
}

// once is an option that can't be there twice.
type once struct{ value *string }

func (o once) String() string { return "" }

func (o once) Set(value string) error {
	if *o.value != "" {
		return errors.New("it is there twice")
	}
	*o.value = value
	return nil
}

func parse(words []string) (arguments, error) {
	var args arguments
	flags := flag.NewFlagSet("utef-check", flag.ContinueOnError)
	flags.SetOutput(io.Discard)
	flags.Var(once{&args.data}, "data", "")
	flags.Var(once{&args.tree}, "tree", "")
	flags.Var(once{&args.image}, "image", "")
	flags.Var(once{&args.list}, "list", "")
	flags.BoolVar(&args.noImage, "no-image", false, "")
	flags.BoolVar(&args.many, "many", false, "")
	if err := flags.Parse(words); err != nil {
		return args, err
	}
	if flags.NArg() != 1 {
		return args, errors.New("there has to be one STREAM, behind the options")
	}
	if args.noImage && args.image != "" {
		return args, errors.New("--image and --no-image contradict each other")
	}
	args.stream = flags.Arg(0)
	return args, nil
}

// hold reads what the reader has besides the streams.
func hold(args arguments) (utef.Options, error) {
	var held utef.Options
	if args.image != "" {
		image, err := utef.IdentifyFile(args.image)
		if err != nil {
			return held, err
		}
		held.Image = &image
	}
	if args.list != "" {
		list, err := utef.ReadList(args.list)
		if err != nil {
			return held, err
		}
		held.List = list
	}
	if args.tree == "" {
		return held, nil
	}
	tree, hasImage, err := readTree(args.tree)
	if err != nil {
		return held, fmt.Errorf("%s: %w", args.tree, err)
	}
	if held.Image != nil && *held.Image != tree.Image {
		return held, fmt.Errorf("%s is not the tree of %s", args.tree, args.image)
	}
	if hasImage && !args.noImage {
		held.Image = &tree.Image
	}
	held.Tree = tree
	return held, nil
}

// readTree takes the first stream of a file. The image is held if it is in the data file of the tree.
func readTree(name string) (tree *utef.Tree, hasImage bool, err error) {
	f, err := os.Open(name)
	if err != nil {
		return nil, false, err
	}
	defer f.Close()
	result, err := utef.NewReader(f, utef.Options{DataFile: name + ".data"}).Next()
	switch {
	case err == io.EOF:
		return nil, false, errors.New("the file is empty")
	case err != nil:
		return nil, false, err
	case result.Refused != nil:
		return nil, false, fmt.Errorf("the tree is refused: %w", result.Refused)
	case result.Tree == nil || len(result.Tree.Items) == 0:
		return nil, false, errors.New("the stream has no tree")
	}
	return result.Tree, result.HasData, nil
}

// check answers for each stream of a file, and says whether all are accepted. Its error is that of a file that can't
// be read.
func check(name, data string, held utef.Options, out io.Writer) (bool, error) {
	f, err := os.Open(name)
	if err != nil {
		return false, err
	}
	defer f.Close()
	info, err := f.Stat()
	if err != nil {
		return false, err
	}
	held.IsPipe = !info.Mode().IsRegular()
	if held.DataFile = data; data == "" && !held.IsPipe {
		held.DataFile = name + ".data"
	}
	buffer := bufio.NewWriter(out)
	defer buffer.Flush()
	allGood, reader := true, utef.NewReader(f, held)
	for {
		result, err := reader.Next()
		if err == io.EOF {
			break
		}
		if err != nil {
			return false, fmt.Errorf("%s: %w", name, err)
		}
		allGood = allGood && result.Refused == nil
		answer(buffer, result, held)
		if held.IsPipe { // Its writer can wait for the answer before it goes on
			if err := buffer.Flush(); err != nil {
				return false, err
			}
		}
	}
	if why := reader.Behind(); why != nil {
		fmt.Fprintf(buffer, "{\"behind\":%s}\n", quote(why.Error()))
	}
	return allGood, buffer.Flush()
}

// answer writes the line for a stream. It is written piece by piece, as a list of changes can mean each item of a large
// tree many times. An error of the buffer comes back when it is flushed.
func answer(out *bufio.Writer, result *utef.Result, held utef.Options) {
	if result.Refused != nil {
		fmt.Fprintf(out, "{\"accepted\":false,\"reason\":%s}\n", quote(result.Refused.Error()))
		return
	}
	fmt.Fprintf(out, "{\"accepted\":true,\"content\":%s", quote(result.Content))
	if result.Content == "tree" {
		items := 0
		if result.Tree != nil {
			items = len(result.Tree.Items)
		}
		fmt.Fprintf(out, ",\"items\":%d", items)
	} else if held.Tree != nil && held.Image != nil {
		out.WriteString(",\"found\":[")
		for i, found := range result.Found {
			if i > 0 {
				out.WriteByte(',')
			}
			fmt.Fprintf(out, "{\"line\":%d,\"items\":[", found.Line)
			for k, item := range found.Items {
				if k > 0 {
					out.WriteByte(',')
				}
				out.WriteByte('"') // A path has nothing that would need an escape
				out.WriteString(held.Tree.Items[item].Path)
				out.WriteByte('"')
			}
			out.WriteString("]}")
		}
		out.WriteByte(']')
	}
	out.WriteString("}\n")
}

func quote(s string) string {
	quoted, _ := json.Marshal(s) // It has no error for a string
	return string(quoted)
}

// checkMany answers for each file that a text file names. An empty line ends the answers for each, also if the file
// can't be read, so that they can be told apart.
func checkMany(args arguments, held utef.Options, out, errs io.Writer) error {
	names, err := os.ReadFile(args.stream)
	if err != nil {
		return err
	}
	if len(names) == 0 {
		return nil
	}
	for _, name := range strings.Split(strings.TrimSuffix(string(names), "\n"), "\n") {
		if _, err := check(name, args.data, held, out); err != nil {
			fmt.Fprintln(errs, err)
		}
		if _, err := io.WriteString(out, "\n"); err != nil {
			return err
		}
	}
	return nil
}
