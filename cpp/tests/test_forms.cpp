// SPDX-License-Identifier: BSD-2-Clause
#include "helpers.h"

#include "utef/bounds.h"
#include "utef/byte_reader.h"
#include "utef/forms.h"

using namespace utef;

namespace {

std::string hex(const Hash& hash) {
    std::string made;
    for (const unsigned char byte : hash) {
        made += literal("0123456789abcdef")[byte >> 4];
        made += literal("0123456789abcdef")[byte & 15];
    }
    return made;
}

std::string hash_of(const std::string& text, std::size_t piece) {
    Sha256 hash;
    for (View<char> left = view_of(text); !left.empty();) {
        const std::size_t now = left.size() < piece ? left.size() : piece;
        hash.add(left.part(0, now));
        left = left.from(now);
    }
    return hex(hash.hash());
}

bool is_good_file(const std::string& name) { return fault_of_file_name(view_of(name)).empty(); }

template <std::size_t N>
bool parses_which(const char (&text)[N]) {
    Which which;
    return parse_which(literal(text), which);
}
template <std::size_t N>
bool parses_address(const char (&text)[N]) {
    std::uint64_t number = 0;
    return parse_address(literal(text), number);
}
template <std::size_t N>
bool parses_path(const char (&text)[N]) {
    std::vector<std::uint64_t> rows;
    return parse_path(literal(text), rows);
}

void test_sha256() {
    CHECK(hash_of("", 1) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(hash_of("abc", 1) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(hash_of("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 7)
          == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK(hash_of(std::string(1000000, 'a'), 4093)
          == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    for (std::size_t size = 50; size < 70; ++size) {  // Where the end takes one block, and where two
        CHECK(hash_of(std::string(size, 'x'), 1) == hash_of(std::string(size, 'x'), 1000));
    }
}

void test_strings() {
    Guid guid = {{}};
    CHECK(parse_guid(literal("000000A1-1111-4111-8111-0000000000A1"), guid) && guid[3] == 0xa1 && guid[15] == 0xa1);
    CHECK(!parse_guid(literal("000000a1-1111-4111-8111-0000000000A1"), guid));
    CHECK(!parse_guid(literal("000000A1-1111-4111-8111-0000000000A"), guid));
    CHECK(!parse_guid(literal("000000A1-1111-4111-81110-000000000A1"), guid));

    CHECK(parses_address("0x0") && parses_address("0x10") && parses_address("0xffffffffffffffff"));
    CHECK(!parses_address("0x") && !parses_address("0x00") && !parses_address("0x01") && !parses_address("0xA"));
    CHECK(!parses_address("0x10000000000000000") && !parses_address("0X1") && !parses_address("10"));

    CHECK(parses_which("all") && parses_which("1/1") && parses_which("2/3") && parses_which("1/9007199254740991"));
    CHECK(!parses_which("0/1") && !parses_which("2/1") && !parses_which("01/2") && !parses_which("1/2/3"));
    CHECK(!parses_which("1/") && !parses_which("/1") && !parses_which("ALL") && !parses_which("1/9007199254740992"));

    CHECK(parses_path("0") && parses_path("0.0.1") && parses_path("5.10") && parses_path("0.9007199254740991"));
    CHECK(!parses_path("") && !parses_path("0.") && !parses_path(".0") && !parses_path("0..1") && !parses_path("0.01"));
    CHECK(!parses_path("0.9007199254740992") && !parses_path("0,1"));

    CHECK(is_fixed_name(literal("dxe-driver")) && is_fixed_name(literal("16-bit")));
    CHECK(!is_fixed_name(literal("")) && !is_fixed_name(literal("-a")) && !is_fixed_name(literal("a-"))
          && !is_fixed_name(literal("a--b")) && !is_fixed_name(literal("A")) && !is_fixed_name(literal("a_b")));
    CHECK(is_message_code(literal("VOL-012")) && !is_message_code(literal("VOL 012")));
    CHECK(is_hex(literal("00ff"), false) && !is_hex(literal("00f"), false) && !is_hex(literal("0F"), false));
    CHECK(is_hex(literal("4...") , true) && !is_hex(literal("4."), false));
}

void test_utf8() {
    const auto size = [](const std::string& text) { return size_of_character(view_of(text), 0); };
    CHECK(size("a") == 1 && size("\xc3\xa9") == 2 && size("\xe2\x82\xac") == 3 && size("\xf0\x9f\x98\x80") == 4);
    CHECK(size("\xf4\x8f\xbf\xbf") == 4 && size("\xf4\x90\x80\x80") == 0 && size("\xf5\x80\x80\x80") == 0);
    CHECK(size("\xc0\x80") == 0 && size("\xc1\xbf") == 0 && size("\xe0\x9f\xbf") == 0 && size("\xf0\x8f\xbf\xbf") == 0);
    CHECK(size("\xed\x9f\xbf") == 3 && size("\xed\xa0\x80") == 0 && size("\xed\xbf\xbf") == 0);
    CHECK(size("\x80") == 0 && size("\xff") == 0 && size("\xe2\x82") == 0 && size("\xc3") == 0 && size("\xc3z") == 0);
    CHECK(count_code_points(literal("a\xc3\xa9\xf0\x9f\x98\x80")) == 3);
}

void test_file_names() {
    CHECK(is_good_file("a.bin") && is_good_file("new files/Another.ffs") && is_good_file(".hidden"));
    CHECK(is_good_file("x.NUL") && is_good_file("NULL") && is_good_file("COM0") && is_good_file("COM10"));
    CHECK(is_good_file(" NUL") && is_good_file("e\xcc\x81") && is_good_file("a\xe2\x80\x8b" "b"));
    CHECK(!is_good_file("") && !is_good_file("/a") && !is_good_file("a/") && !is_good_file("a//b"));
    CHECK(!is_good_file(".") && !is_good_file("..") && !is_good_file("a/../b") && !is_good_file("a/...") );
    CHECK(!is_good_file("a ") && !is_good_file("a.") && !is_good_file("a./b") && !is_good_file(" . "));
    CHECK(!is_good_file("a\\b") && !is_good_file("a:b") && !is_good_file("a\nb") && !is_good_file("a\x7f"));
    CHECK(!is_good_file("a\xc2\x85") && is_good_file("a\xc2\xa0" "b") && !is_good_file(std::string("a\0b", 3)));
    CHECK(!is_good_file("NUL") && !is_good_file("nul.a.b") && !is_good_file("nul .txt") && !is_good_file("d/Con"));
    CHECK(!is_good_file("CONIN$") && !is_good_file("conout$.x") && !is_good_file("CLOCK$") && !is_good_file("lpt9"));
    CHECK(!is_good_file("COM\xc2\xb9") && !is_good_file("LPT\xc2\xb2.txt") && !is_good_file("com\xc2\xb3"));
    CHECK(is_good_file("COM\xc2\xb4"));
    CHECK(is_good_file(std::string(255, 'a')) && !is_good_file(std::string(256, 'a')));
    const std::string part = std::string(255, 'a') + "/";
    CHECK(is_good_file(repeated(part, 15) + std::string(255, 'b')));           // 4095 bytes
    CHECK(is_good_file(repeated(part, 15) + std::string(127, 'b') + "/" + std::string(128, 'b')));
    CHECK(!is_good_file(repeated(part, 15) + std::string(128, 'b') + "/" + std::string(128, 'b')));
}

void test_names() {
    // The search needs sorted lists, and each name has to be found where it is
    const NameList types = names_of(List::Type);
    for (std::size_t i = 0; i < types.size(); ++i) {
        CHECK(find_name(types, types[i]) == i);
    }
    CHECK(find_name(types, literal("no-such-type")) == NO_NAME && find_name(types, literal("")) == NO_NAME);
    CHECK(names_of(List::Kind)[static_cast<std::size_t>(Kind::MadeUp)] == literal("made-up"));
    const TypeFacts section = facts_of(Type::Section), volume = facts_of(Type::Volume), slic = facts_of(Type::SlicData);
    CHECK(section.has_number && section.has_guid && section.has_subtype && !section.has_microcode);
    CHECK(!volume.has_number && volume.has_guid && !slic.has_guid && slic.has_subtype);
    CHECK(facts_of(Type::AmdMicrocode).has_microcode && !facts_of(Type::FreeSpace).has_subtype);
    CHECK(section.is_first && section.kind == ItemKind::Section && volume.kind == ItemKind::Volume);
    CHECK(facts_of(Type::File).kind == ItemKind::File && facts_of(Type::AmdMicrocode).kind == ItemKind::Microcode);
    CHECK(slic.kind == ItemKind::Other && slic.subtypes == List::SubtypeOfSlicData);
    // A name that isn't in a list, and the type with such a name
    CHECK(type_of(literal("section")) == Type::Section && type_of(literal("no-such-type")) == UNKNOWN_TYPE);
    const TypeFacts unknown = facts_of(UNKNOWN_TYPE);
    CHECK(!unknown.is_first && unknown.kind == ItemKind::Other && names_of(unknown.subtypes).empty());
}

void test_byte_reader() {
    ByteReader bytes(literal("\x01\x02\x03\xff" "ab"));
    CHECK(bytes.left() == 6 && bytes.take_big_32() == 0x010203ff && bytes.position() == 4);
    CHECK(!bytes.take_if('b') && bytes.take_if('a') && bytes.rest() == literal("b"));
    CHECK(bytes.since(3) == literal("\xff" "a") && bytes.take(1) == literal("b") && bytes.at_end());
    CHECK(!bytes.take_if('b') && bytes.take(0).empty());
}

}  // namespace

void test_forms() {
    test_sha256();
    test_strings();
    test_utf8();
    test_file_names();
    test_names();
    test_byte_reader();
}
