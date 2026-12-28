/* SPDX-License-Identifier: BSD-2-Clause */
/* What stands before, between and behind streams */
#include "test.h"

/* One letter for each line, as the cases say. A dot takes the last line feed away again */
static void lines(doc *U_NONNULL d, const char *U_NONNULL letters)
{
    doc_clear(d);
    for (; *letters != 0; letters++) {
        switch (*letters) {
        case 's': start(d, "findings", 64, ""); break;
        case 'S': start(d, "findings", 64, ",\"data\":1"); break;
        case 'e': end(d, "done"); break;
        case 'm': doc_add(d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\"}\n"); break;
        case 'x': doc_add(d, "{\"kind\":\"end\",\"exit\":\"done\",\"exit_code\":1e2}\n"); break;
        case 'X': doc_add(d, "{\"kind\":\"start\",\"a\":NaN}\n"); break;
        case 'E': doc_add(d, "{\"\\u006bind\":\"\\u0065nd\",\"exit\":\"done\",\"exit_code\":0}\n"); break;
        case 'k': doc_add(d, "{\"kind\":\"other\"}\n"); break;
        case 'K': doc_add(d, "{\"kind\":[\"end\"]}\n"); break;
        case 'n': doc_add(d, "{}\n"); break;
        case 'b': doc_add(d, "\n"); break;
        case 'w': doc_add(d, " {\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\"}\n"); break;
        case 'r': doc_add(d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\"}\r\n"); break;
        case 'R': doc_add(d, "{\"kind\":\"message\",\r\"level\":\"info\",\"code\":\"a\",\"text\":\"b\"}\n"); break;
        case 'u': doc_add(d, "\xef\xbb\xbf"); break;
        case 'g': doc_add(d, "garbage\n"); break;
        case '8': doc_add(d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"\xff\"}\n"); break;
        case 'l':
            doc_add(d, "{\"kind\":\"end\",\"exit\":\"done\",\"exit_code\":0,\"x-a\":\"");
            doc_fill(d, 'a', 1 << 20);
            doc_add(d, "\"}\n");
            break;
        case '.': d->size--; break;
        default: break;
        }
    }
}

static void says(const char *U_NONNULL letters, const char *U_NONNULL answer)
{
    doc d = {NULL, 0, 0};
    lines(&d, letters);
    EXPECT(&d, &nothing, answer);
    doc_free(&d);
}

static void test_order(void)
{
    says("", "");
    says("se", "findings");
    says("smme", "findings");
    says("sEse", "findings; findings");
    says("semsesse", "findings; behind");
    says("sese", "findings; findings");
    /* Before the first start */
    says("b", "no");
    says("b.", "");
    says("bse", "no");
    says("use", "no");
    says("mse", "no");
    says("ese", "no");
    says("xse", "no");
    says("Xse", "no");
    says("kse", "no");
    says("lse", "no");
    says("g.", "no");
    says("s.", "no");
    /* Behind an end */
    says("seb", "findings; behind");
    says("seg.", "findings; behind");
    says("ses.", "findings; behind");
    says("segse", "findings; behind");
    says("see", "findings; behind");
    says("sexse", "findings; behind");
    says("seXe", "findings; behind");
    says("selse", "findings; behind");
    says("sew", "findings; behind");
    says("seu", "findings; behind");
    says("seuse", "findings; behind");
    says("skeb", "no; behind");
    /* Inside of a stream, a wrong line refuses its own stream only */
    says("sxmese", "no; findings");
    says("s8ese", "no; findings");
    says("skese", "no; findings");
    says("snese", "no; findings");
    says("sKese", "no; findings");
    says("slese", "no; findings");
    says("sekse", "findings; behind");
    says("Sese", "no; findings");
    /* But what breaks the order refuses all behind it, also in a stream that is refused already */
    says("s", "no");
    says("sm", "no");
    says("se.", "no");
    says("sese.", "findings; no");
    says("ses", "findings; no");
    says("sesmse", "findings; no");
    says("sbese", "no");
    says("swese", "no");
    says("srese", "no");
    says("sRese", "no");
    says("smse", "no");
    says("sxse", "no");
    says("sXse", "no");
    says("skbese", "no");
    says("skes", "no; no");
    says("slse", "no");
}

/* Two streams that are cut off behind each of their bytes */
static void test_cut_off(void)
{
    doc d = {NULL, 0, 0};
    size_t size, first, second_start, all;
    lines(&d, "sme");
    first = d.size;
    lines(&d, "smes");
    second_start = d.size;
    lines(&d, "smesme");
    all = d.size;
    for (size = 0; size <= all; size++) {
        d.size = size;
        EXPECT(&d, &nothing, size == 0 ? "" : size < first ? "no" : size == first ? "findings" :
               size < second_start ? "findings; behind" : size < all ? "findings; no" : "findings; findings");
    }
    doc_free(&d);
}

#define DATA ",\"data\":{\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\",\"size\":64}"

/* Trees with data in one input */
static void test_second_data(void)
{
    doc d = {NULL, 0, 0};
    int i;
    holds missing = nothing;
    missing.data = UTEF_DATA_MISSING;
    for (i = 0; i < 3; i++) { /* The second one is without data, so it stands */
        start(&d, "tree", 64, i == 1 ? "" : DATA);
        item(&d, "0", PADDING, 0, 0, 64, "0+64", "");
        end(&d, "done");
    }
    EXPECT(&d, &nothing, "tree 1; tree 1; no");
    EXPECT(&d, &missing, "no; tree 1; no");
    doc_clear(&d);
    start(&d, "findings", 64, DATA); /* Refused, but its data counts */
    end(&d, "done");
    start(&d, "tree", 64, DATA);
    item(&d, "0", PADDING, 0, 0, 64, "0+64", "");
    end(&d, "done");
    EXPECT(&d, &nothing, "no; no");
    doc_free(&d);
}

static void test_starts(void)
{
    static const struct {
        const char *U_NONNULL line;
        const char *U_NONNULL answer;
    } starts[] = {
        {"\"format\":\"utef\",\"version\":1,\"content\":\"run\",\"program\":\"a\",\"program_version\":\"1\"", "run"},
        {"\"format\":\"UTEF\",\"version\":1,\"content\":\"run\",\"program\":\"a\",\"program_version\":\"1\"", "no"},
        {"\"format\":\"utef\",\"version\":0,\"content\":\"run\",\"program\":\"a\",\"program_version\":\"1\"", "no"},
        {"\"format\":\"utef\",\"version\":2,\"content\":\"run\",\"program\":\"a\",\"program_version\":\"1\"", "no"},
        {"\"format\":\"utef\",\"version\":\"1\",\"content\":\"run\",\"program\":\"a\",\"program_version\":\"1\"", "no"},
        {"\"format\":\"utef\",\"content\":\"run\",\"program\":\"a\",\"program_version\":\"1\"", "no"},
        {"\"format\":\"utef\",\"version\":1,\"content\":\"walk\",\"program\":\"a\",\"program_version\":\"1\"", "no"},
        {"\"format\":\"utef\",\"version\":1,\"program\":\"a\",\"program_version\":\"1\"", "no"},
        {"\"format\":\"utef\",\"version\":1,\"content\":\"run\",\"program\":\"a\"", "no"},
        {"\"format\":\"utef\",\"version\":1,\"content\":\"run\",\"program\":\"\",\"program_version\":\"1\"", "no"},
        {"\"format\":\"utef\",\"version\":1,\"content\":\"run\",\"program\":\"a\",\"program_version\":\"1\",\"a\":0",
         "run"},
        {"\"format\":\"utef\",\"version\":1,\"content\":\"run\",\"program\":\"a\",\"program_version\":\"1\","
         "\"line\":1", "no"},
        {"\"format\":\"utef\",\"version\":1,\"content\":\"run\",\"program\":\"a\",\"program_version\":\"1\","
         "\"image\":{\"sha256\":\"00\",\"size\":1}", "no"}};
    doc d = {NULL, 0, 0};
    size_t i;
    for (i = 0; i < sizeof starts / sizeof *starts; i++) {
        doc_clear(&d);
        doc_add(&d, "{\"kind\":\"start\",%s}\n", starts[i].line);
        end(&d, "done");
        EXPECT(&d, &nothing, starts[i].answer);
    }
    doc_free(&d);
}

static void test_problems(void)
{
    static const char *const contents[] = {"tree", "findings", "outcome", "run"};
    doc d = {NULL, 0, 0};
    size_t i;
    for (i = 0; i < 4; i++) {
        doc_clear(&d);
        start(&d, contents[i], -1, "");
        doc_add(&d, "{\"kind\":\"problem\",\"text\":\"a\"}\n");
        end(&d, "wrong-file");
        EXPECT(&d, &nothing, contents[i]);
        doc_clear(&d);
        start(&d, contents[i], -1, "");
        doc_add(&d, "{\"kind\":\"problem\",\"text\":\"a\"}\n");
        end(&d, "done");
        REFUSE(&d, &nothing, "there was a problem");
        doc_clear(&d);
        start(&d, contents[i], 64, "");
        doc_add(&d, "{\"kind\":\"problem\",\"text\":\"a\"}\n{\"kind\":\"problem\",\"text\":\"a\"}\n");
        end(&d, "wrong-file");
        REFUSE(&d, &nothing, "only the end");
        doc_clear(&d);
        start(&d, contents[i], 64, "");
        doc_add(&d, "{\"kind\":\"message\",\"level\":\"info\",\"code\":\"a\",\"text\":\"b\"}\n");
        doc_add(&d, "{\"kind\":\"problem\",\"text\":\"a\"}\n");
        end(&d, "wrong-file");
        REFUSE(&d, &nothing, "directly behind the start");
        doc_clear(&d);
        start(&d, contents[i], -1, "");
        end(&d, "wrong-file");
        if (i == 3)
            EXPECT(&d, &nothing, "run"); /* Only this one needs no image if nothing points to an item */
        else
            REFUSE(&d, &nothing, "names no image");
    }
    doc_clear(&d);
    start(&d, "outcome", -1, "");
    doc_add(&d, "{\"kind\":\"problem\",\"text\":\"a\"}\n");
    end(&d, "refused");
    REFUSE(&d, &nothing, "no line says why");
    doc_free(&d);
}

void test_streams(void)
{
    test_order();
    test_cut_off();
    test_second_data();
    test_starts();
    test_problems();
}
