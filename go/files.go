// SPDX-License-Identifier: BSD-2-Clause

package utef

import (
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"io"
	"os"
)

// openRegular opens a file that isn't a pipe or a device. It is looked at before it is opened, as opening a pipe would
// wait for somebody who writes to it, and once more behind that, as it could have been replaced.
func openRegular(name string) (*os.File, int64, error) {
	info, err := os.Stat(name)
	if err != nil {
		return nil, 0, err
	}
	if !info.Mode().IsRegular() {
		return nil, 0, fmt.Errorf("%s is no regular file", name)
	}
	f, err := os.Open(name)
	if err != nil {
		return nil, 0, err
	}
	if info, err = f.Stat(); err == nil && !info.Mode().IsRegular() {
		err = fmt.Errorf("%s is no regular file", name)
	}
	if err != nil {
		f.Close()
		return nil, 0, err
	}
	return f, info.Size(), nil
}

// IdentifyFile returns the hash and the size of a file, such as an image. No stream can name one that is too large, so
// that has no hash.
func IdentifyFile(name string) (FileID, error) {
	f, size, err := openRegular(name)
	if err != nil {
		return FileID{}, err
	}
	defer f.Close()
	if size > maxFileSize {
		return FileID{Size: uint64(size)}, nil
	}
	hash := sha256.New()
	if _, err := io.CopyN(hash, f, size); err != nil {
		return FileID{}, fmt.Errorf("%s: %w", name, err)
	}
	return FileID{hex.EncodeToString(hash.Sum(nil)), uint64(size)}, nil
}

// checkData compares a data file with what the stream says about it and about the image at its begin. It reads no more
// bytes than the stream names, and keeps none of them.
func checkData(name string, data, image FileID) error {
	if data.Size < image.Size {
		return errors.New("the data file is smaller than the image that it begins with")
	}
	if name == "" {
		return errors.New("the stream names a data file, and there is none")
	}
	f, size, err := openRegular(name)
	if err != nil {
		return fmt.Errorf("the data file can't be read: %w", err)
	}
	defer f.Close()
	if uint64(size) != data.Size {
		return fmt.Errorf("the data file has %d bytes and not %d", size, data.Size)
	}
	hash := sha256.New()
	for _, part := range []struct {
		size uint64
		sum  string
		what string
	}{
		{image.Size, image.SHA256, "the image at the begin of the data file"},
		{data.Size - image.Size, data.SHA256, "the data file"},
	} {
		if _, err := io.CopyN(hash, f, int64(part.size)); err != nil {
			return fmt.Errorf("the data file can't be read: %w", err)
		}
		if hex.EncodeToString(hash.Sum(nil)) != part.sum {
			return fmt.Errorf("%s has another hash than the stream says", part.what)
		}
	}
	if n, err := f.Read(make([]byte, 1)); n != 0 || err != io.EOF {
		return errors.New("the data file has become longer while it was read")
	}
	return nil
}
