// SPDX-License-Identifier: BSD-2-Clause
// Uses the library from C++, where its header has to be good too
#include "../utef.h"

#include <cstdio>
#include <cstring>

static int count_stream(void *context, const utef_stream *stream)
{
    *static_cast<int *>(context) += stream->is_accepted;
    return 0;
}

int main()
{
    static const char stream[] =
        "{\"kind\":\"start\",\"format\":\"utef\",\"version\":1,\"content\":\"changes\"}\n{\"kind\":\"end\"}\n";
    utef_options options;
    int accepted = 0;
    std::memset(&options, 0, sizeof options);
    options.call.context = &accepted;
    options.call.stream = count_stream;
    utef_reader *reader = utef_reader_new(&options);
    if (reader == nullptr)
        return 2;
    const utef_text bytes = {reinterpret_cast<const uint8_t *>(stream), sizeof stream - 1};
    const bool is_read = utef_reader_feed(reader, bytes) == UTEF_OK && utef_reader_finish(reader) == UTEF_OK;
    utef_reader_free(reader);
    std::printf("From C++: %s\n", is_read && accepted == 1 ? "right" : "wrong");
    return is_read && accepted == 1 ? 0 : 1;
}
