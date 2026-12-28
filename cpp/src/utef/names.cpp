// SPDX-License-Identifier: BSD-2-Clause
// scripts/make_names.py makes this file from schema/utef.schema.json. Change that one, and not this.

#include "names.h"

#include <array>

namespace utef {
namespace {

constexpr std::array<View<char>, 3> ACCESS_HOW_NAMES = {{
    literal("read"), literal("run"), literal("write")
}};

constexpr std::array<View<char>, 2> AMOUNT_NAMES = {{
    literal("full"), literal("partial")
}};

constexpr std::array<View<char>, 16> BUILD_ERROR_NAMES = {{
    literal("has-to-stay"), literal("items-dont-fill"), literal("linked-two-ways"), literal("needs-newer-version"),
    literal("no-room"), literal("no-such-item"), literal("not-packable"), literal("not-placeable"),
    literal("other-boot-block"), literal("other-size"), literal("other-unpacked-size"), literal("overlapping"),
    literal("overwrites-itself"), literal("places-change"), literal("size-too-large"), literal("unusable-stream")
}};

constexpr std::array<View<char>, 2> BY_NAMES = {{
    literal("hash"), literal("signature")
}};

constexpr std::array<View<char>, 5> CONTENT_NAMES = {{
    literal("changes"), literal("findings"), literal("outcome"), literal("run"), literal("tree")
}};

constexpr std::array<View<char>, 5> DO_NAMES = {{
    literal("insert"), literal("keep"), literal("patch"), literal("remove"), literal("replace")
}};

constexpr std::array<View<char>, 7> ENDING_NAMES = {{
    literal("exit"), literal("fault"), literal("limit"), literal("loop"), literal("reset"), literal("returned"),
    literal("waits")
}};

constexpr std::array<View<char>, 9> EXIT_NAMES = {{
    literal("done"), literal("ended-otherwise"), literal("no-memory"), literal("nothing-to-change"),
    literal("open-questions"), literal("refused"), literal("wrong-arguments"), literal("wrong-file"),
    literal("wrong-list")
}};

constexpr std::array<View<char>, 10> HOW_NAMES = {{
    literal("any"), literal("gpi"), literal("guid"), literal("io-trap"), literal("power-button"), literal("sleep"),
    literal("software"), literal("standby-button"), literal("timer"), literal("usb")
}};

constexpr std::array<View<char>, 8> INTERFACE_CHANGE_NAMES = {{
    literal("called"), literal("found"), literal("installed"), literal("missing"), literal("removed"),
    literal("stand-in"), literal("unmet"), literal("waited-for")
}};

constexpr std::array<View<char>, 89> KEY_NAMES = {{
    literal("address"), literal("alignment"), literal("allowed"), literal("amount"), literal("at"), literal("body"),
    literal("boot_mode"), literal("buffer"), literal("by"), literal("bytes"), literal("causes"), literal("change"),
    literal("code"), literal("code_type"), literal("content"), literal("continues"), literal("coverage"),
    literal("data"), literal("do"), literal("ending"), literal("error"), literal("exit"), literal("exit_code"),
    literal("file"), literal("find"), literal("form"), literal("format"), literal("from"), literal("function"),
    literal("guid"), literal("header"), literal("how"), literal("id"), literal("ignored_writes"), literal("image"),
    literal("image_ranges"), literal("in_the_way"), literal("info"), literal("inner"), literal("item"),
    literal("items"), literal("kind"), literal("level"), literal("line"), literal("list"), literal("microcode"),
    literal("missing"), literal("module"), literal("name"), literal("new_image"), literal("number"), literal("offset"),
    literal("packed_size"), literal("packing"), literal("part"), literal("patches"), literal("path"), literal("place"),
    literal("plan"), literal("port"), literal("position"), literal("program"), literal("program_version"),
    literal("provider"), literal("reason"), literal("region"), literal("result"), literal("risk"), literal("role"),
    literal("sha256"), literal("size"), literal("status"), literal("status_name"), literal("subtype"), literal("tail"),
    literal("text"), literal("times"), literal("tried"), literal("type"), literal("value"), literal("version"),
    literal("volume"), literal("wanted_for"), literal("ways_out"), literal("what"), literal("where"), literal("which"),
    literal("write"), literal("written")
}};

constexpr std::array<View<char>, 23> KIND_NAMES = {{
    literal("access"), literal("call"), literal("change"), literal("code"), literal("end"), literal("handler"),
    literal("hob"), literal("interface"), literal("item"), literal("log"), literal("made-up"), literal("message"),
    literal("module"), literal("note"), literal("problem"), literal("question"), literal("refusal"), literal("remark"),
    literal("resolved"), literal("service"), literal("start"), literal("state"), literal("variable")
}};

constexpr std::array<View<char>, 3> LEVEL_NAMES = {{
    literal("error"), literal("info"), literal("warning")
}};

constexpr std::array<View<char>, 2> LIST_FORM_NAMES = {{
    literal("text"), literal("utef")
}};

constexpr std::array<View<char>, 25> LOG_RESULT_NAMES = {{
    literal("changed"), literal("copied"), literal("failed"), literal("grown"), literal("inserted"), literal("kept"),
    literal("linked"), literal("moved"), literal("new-version"), literal("not-linked"), literal("not-packed"),
    literal("other-header"), literal("packed"), literal("passed"), literal("removed"), literal("renewed"),
    literal("reordered"), literal("replaced"), literal("right-now"), literal("shrunk"), literal("stays"),
    literal("tried"), literal("unaligned"), literal("unchanged"), literal("widened")
}};

constexpr std::array<View<char>, 16> PACKING_NAMES = {{
    literal("brotli"), literal("chunks"), literal("efi11"), literal("gzip"), literal("huffman"), literal("lz4"),
    literal("lzma"), literal("lzma-intel-legacy"), literal("lzma-split-code"), literal("lzma-x86"), literal("tiano"),
    literal("unknown"), literal("xor"), literal("xz"), literal("zlib"), literal("zstd")
}};

constexpr std::array<View<char>, 1> PART_NAMES = {{
    literal("body")
}};

constexpr std::array<View<char>, 3> POSITION_NAMES = {{
    literal("after"), literal("before"), literal("into")
}};

constexpr std::array<View<char>, 7> REASON_NAMES = {{
    literal("build"), literal("container"), literal("new-message"), literal("not-linked"), literal("not-parsed"),
    literal("other-tree"), literal("pfr-capsule")
}};

constexpr std::array<View<char>, 2> REMARK_LEVEL_NAMES = {{
    literal("error"), literal("info")
}};

constexpr std::array<View<char>, 9> RISK_NAMES = {{
    literal("broken-hash"), literal("larger-window"), literal("moved-target"), literal("own-file"), literal("recovery"),
    literal("start-order"), literal("unverified-hash"), literal("volume-version"), literal("wrong-checksum")
}};

constexpr std::array<View<char>, 2> ROLE_NAMES = {{
    literal("main"), literal("needed")
}};

constexpr std::array<View<char>, 4> SUBTYPE_OF_ACPI_TABLE_NAMES = {{
    literal("aml"), literal("data"), literal("facs"), literal("unknown")
}};

constexpr std::array<View<char>, 3> SUBTYPE_OF_AMI_BOOT_GUARD_SETTINGS_NAMES = {{
    literal("backup"), literal("primary"), literal("unknown")
}};

constexpr std::array<View<char>, 5> SUBTYPE_OF_AMI_DMI_STORE_NAMES = {{
    literal("four-byte-records"), literal("nine-byte-records"), literal("seven-byte-records"),
    literal("six-byte-records"), literal("unknown")
}};

constexpr std::array<View<char>, 3> SUBTYPE_OF_AMI_HASHED_ROM_LAYOUT_ENTRY_NAMES = {{
    literal("data"), literal("unknown"), literal("volume")
}};

constexpr std::array<View<char>, 9> SUBTYPE_OF_BIOS_INFO_ENTRY_NAMES = {{
    literal("acm"), literal("ibb"), literal("manifest"), literal("microcode"), literal("not-in-fit"), literal("policy"),
    literal("post-ibb"), literal("unknown"), literal("unused")
}};

constexpr std::array<View<char>, 5> SUBTYPE_OF_CAPSULE_NAMES = {{
    literal("aptio-signed"), literal("aptio-unsigned"), literal("toshiba"), literal("uefi"), literal("unknown")
}};

constexpr std::array<View<char>, 27> SUBTYPE_OF_CBFS_FILE_NAMES = {{
    literal("amd-firmware"), literal("boot-block"), literal("boot-splash"), literal("cache"), literal("cmos-default"),
    literal("cmos-layout"), literal("deleted"), literal("efi"), literal("empty"), literal("fit-payload"),
    literal("fsp"), literal("intel-fit"), literal("master-header"), literal("mbi"), literal("microcode"),
    literal("mma"), literal("mrc"), literal("mrc-cache"), literal("old-stage"), literal("option-rom"),
    literal("payload"), literal("raw"), literal("spd"), literal("stage"), literal("structure"), literal("unknown"),
    literal("vsa")
}};

constexpr std::array<View<char>, 3> SUBTYPE_OF_CBFS_PAYLOAD_SEGMENT_NAMES = {{
    literal("code"), literal("data"), literal("unknown")
}};

constexpr std::array<View<char>, 20> SUBTYPE_OF_CHIPSET_FIRMWARE_NAMES = {{
    literal("amd"), literal("asus"), literal("cypress"), literal("ene"), literal("hp"), literal("huawei"),
    literal("infineon"), literal("insyde"), literal("intel"), literal("ite"), literal("loader"), literal("microchip"),
    literal("nuvoton"), literal("page"), literal("parade"), literal("part"), literal("parts"), literal("smsc"),
    literal("ti"), literal("unknown")
}};

constexpr std::array<View<char>, 2> SUBTYPE_OF_CONTROLLER_BIOS_VERSION_NAMES = {{
    literal("microchip"), literal("unknown")
}};

constexpr std::array<View<char>, 5> SUBTYPE_OF_CPD_PARTITION_NAMES = {{
    literal("code"), literal("key"), literal("manifest"), literal("metadata"), literal("unknown")
}};

constexpr std::array<View<char>, 5> SUBTYPE_OF_DELL_DVAR_ENTRY_NAMES = {{
    literal("invalid"), literal("name-id"), literal("name-string"), literal("namespace-guid"), literal("unknown")
}};

constexpr std::array<View<char>, 5> SUBTYPE_OF_DIRECTORY_REGION_NAMES = {{
    literal("bios-l1"), literal("bios-l2"), literal("psp-l1"), literal("psp-l2"), literal("unknown")
}};

constexpr std::array<View<char>, 6> SUBTYPE_OF_DIRECTORY_TABLE_NAMES = {{
    literal("bios"), literal("combo"), literal("firmware-entry"), literal("ish"), literal("psp"), literal("unknown")
}};

constexpr std::array<View<char>, 4> SUBTYPE_OF_DIRECTORY_TABLE_ENTRY_NAMES = {{
    literal("bios"), literal("combo"), literal("psp"), literal("unknown")
}};

constexpr std::array<View<char>, 5> SUBTYPE_OF_EVSA_ENTRY_NAMES = {{
    literal("data"), literal("guid"), literal("invalid"), literal("name"), literal("unknown")
}};

constexpr std::array<View<char>, 3> SUBTYPE_OF_EXECUTABLE_IMAGE_NAMES = {{
    literal("pe32"), literal("te"), literal("unknown")
}};

constexpr std::array<View<char>, 18> SUBTYPE_OF_FILE_NAMES = {{
    literal("application"), literal("combined-pei-dxe"), literal("combined-smm-dxe"), literal("dxe-core"),
    literal("dxe-driver"), literal("freeform"), literal("mm-standalone-core"), literal("mm-standalone-module"),
    literal("pad"), literal("pei-core"), literal("pei-module"), literal("phoenix-flash-code"), literal("raw"),
    literal("sec-core"), literal("smm-core"), literal("smm-module"), literal("unknown"), literal("volume-image")
}};

constexpr std::array<View<char>, 4> SUBTYPE_OF_FLASH_DESCRIPTOR_NAMES = {{
    literal("backup"), literal("main"), literal("spare"), literal("unknown")
}};

constexpr std::array<View<char>, 3> SUBTYPE_OF_FPT_ENTRY_NAMES = {{
    literal("invalid"), literal("unknown"), literal("valid")
}};

constexpr std::array<View<char>, 9> SUBTYPE_OF_FPT_PARTITION_NAMES = {{
    literal("code"), literal("data"), literal("effs"), literal("generic"), literal("glut"), literal("nvram"),
    literal("one"), literal("unknown"), literal("zero")
}};

constexpr std::array<View<char>, 6> SUBTYPE_OF_FSP_INFO_HEADER_NAMES = {{
    literal("fsp-m"), literal("fsp-o"), literal("fsp-s"), literal("fsp-t"), literal("unknown"), literal("whole")
}};

constexpr std::array<View<char>, 4> SUBTYPE_OF_FSP_SETTINGS_NAMES = {{
    literal("fsp-m"), literal("fsp-s"), literal("fsp-t"), literal("unknown")
}};

constexpr std::array<View<char>, 3> SUBTYPE_OF_HP_BOOT_BLOCK_NAMES = {{
    literal("backup"), literal("signature"), literal("unknown")
}};

constexpr std::array<View<char>, 3> SUBTYPE_OF_IFWI_PARTITION_NAMES = {{
    literal("boot"), literal("data"), literal("unknown")
}};

constexpr std::array<View<char>, 5> SUBTYPE_OF_IMAGE_NAMES = {{
    literal("amd"), literal("intel"), literal("me-update"), literal("uefi"), literal("unknown")
}};

constexpr std::array<View<char>, 4> SUBTYPE_OF_INTEL_ACM_NAMES = {{
    literal("boot-guard"), literal("startup"), literal("txt"), literal("unknown")
}};

constexpr std::array<View<char>, 3> SUBTYPE_OF_ME_MANIFEST_ENTRY_NAMES = {{
    literal("extension"), literal("module"), literal("unknown")
}};

constexpr std::array<View<char>, 5> SUBTYPE_OF_ME_MODULE_NAMES = {{
    literal("chunk-table"), literal("code"), literal("huffman-data"), literal("manifest"), literal("unknown")
}};

constexpr std::array<View<char>, 6> SUBTYPE_OF_NVAR_ENTRY_NAMES = {{
    literal("data"), literal("full"), literal("invalid"), literal("invalid-link"), literal("link"), literal("unknown")
}};

constexpr std::array<View<char>, 4> SUBTYPE_OF_PADDING_NAMES = {{
    literal("data"), literal("one"), literal("unknown"), literal("zero")
}};

constexpr std::array<View<char>, 8> SUBTYPE_OF_PFR_BLOCK_NAMES = {{
    literal("attestation-manifest"), literal("bmc-capsule"), literal("bmc-manifest"), literal("controller-capsule"),
    literal("platform-manifest"), literal("unknown"), literal("update-capsule"), literal("volume-manifest")
}};

constexpr std::array<View<char>, 4> SUBTYPE_OF_PFR_BLOCK_ENTRY_NAMES = {{
    literal("definition"), literal("measurement"), literal("unknown"), literal("update-pages")
}};

constexpr std::array<View<char>, 8> SUBTYPE_OF_PICTURE_NAMES = {{
    literal("bmp"), literal("gif"), literal("jpeg"), literal("pcx"), literal("png"), literal("tga"), literal("unknown"),
    literal("webp")
}};

constexpr std::array<View<char>, 3> SUBTYPE_OF_PPAM_MANIFEST_NAMES = {{
    literal("signed"), literal("unknown"), literal("unsigned")
}};

constexpr std::array<View<char>, 5> SUBTYPE_OF_PSP_FILE_NAMES = {{
    literal("any"), literal("bios"), literal("psp"), literal("unknown"), literal("unlisted")
}};

constexpr std::array<View<char>, 25> SUBTYPE_OF_REGION_NAMES = {{
    literal("bios"), literal("bios-l1"), literal("bios-l2"), literal("bios2"), literal("descriptor"),
    literal("dev-exp1"), literal("dev-exp2"), literal("ec"), literal("ese"), literal("gbe"), literal("ie"),
    literal("imd"), literal("me"), literal("microcode"), literal("osse"), literal("padding"), literal("pdr"),
    literal("psp-l1"), literal("psp-l2"), literal("ptt"), literal("reserved1"), literal("reserved2"), literal("tgbe1"),
    literal("tgbe2"), literal("unknown")
}};

constexpr std::array<View<char>, 20> SUBTYPE_OF_SECTION_NAMES = {{
    literal("16-bit"), literal("compressed"), literal("disposable"), literal("dxe-depex"), literal("freeform-guid"),
    literal("guid-defined"), literal("insyde-postcode"), literal("mm-depex"), literal("pe32"), literal("pei-depex"),
    literal("phoenix-code-reference"), literal("phoenix-pe32"), literal("phoenix-postcode"), literal("pic"),
    literal("raw"), literal("te"), literal("ui"), literal("unknown"), literal("version"), literal("volume-image")
}};

constexpr std::array<View<char>, 3> SUBTYPE_OF_SLIC_DATA_NAMES = {{
    literal("marker"), literal("pubkey"), literal("unknown")
}};

constexpr std::array<View<char>, 2> SUBTYPE_OF_STARTUP_AP_DATA_ENTRY_NAMES = {{
    literal("unknown"), literal("x86-128k")
}};

constexpr std::array<View<char>, 3> SUBTYPE_OF_SYSF_ENTRY_NAMES = {{
    literal("invalid"), literal("normal"), literal("unknown")
}};

constexpr std::array<View<char>, 3> SUBTYPE_OF_VAR2_ENTRY_NAMES = {{
    literal("group"), literal("unknown"), literal("variable")
}};

constexpr std::array<View<char>, 6> SUBTYPE_OF_VOLUME_NAMES = {{
    literal("apple-microcode"), literal("ffs2"), literal("ffs3"), literal("nvram"), literal("phoenix"),
    literal("unknown")
}};

constexpr std::array<View<char>, 6> SUBTYPE_OF_VSS_ENTRY_NAMES = {{
    literal("apple"), literal("auth"), literal("intel"), literal("invalid"), literal("standard"), literal("unknown")
}};

constexpr std::array<View<char>, 196> TYPE_NAMES = {{
    literal("absolute-agent"), literal("acpi-table"), literal("amd-microcode"), literal("ami-boot-guard-settings"),
    literal("ami-dmi-entry"), literal("ami-dmi-store"), literal("ami-firmware-id"), literal("ami-hashed-rom-layout"),
    literal("ami-hashed-rom-layout-entry"), literal("ami-microcode-table"), literal("ami-rom-layout"),
    literal("ami-rom-layout-entry"), literal("ami-sign-on"), literal("apcb-block"), literal("apcb-entry"),
    literal("apcb-group"), literal("aptio-capsule-header"), literal("asus-backup-store"), literal("bios-guard-script"),
    literal("bios-id"), literal("bios-info-entry"), literal("bios-info-table"), literal("boot-guard-boot-policy"),
    literal("boot-guard-key-manifest"), literal("boot-policy-element"), literal("bpdt-entry"),
    literal("bpdt-partition"), literal("bpdt-store"), literal("capsule"), literal("cbfs-file"),
    literal("cbfs-file-system"), literal("cbfs-payload-segment"), literal("certificate"), literal("chipset-firmware"),
    literal("cmdb-store"), literal("controller-bios-version"), literal("controller-directory"),
    literal("controller-directory-entry"), literal("controller-firmware"), literal("controller-manifest"),
    literal("controller-range-list"), literal("coreboot-archive"), literal("coreboot-archive-file"),
    literal("coreboot-flash-map"), literal("coreboot-flash-map-area"), literal("cpd-entry"), literal("cpd-extension"),
    literal("cpd-extension-entry"), literal("cpd-partition"), literal("cpd-store"), literal("cpd-version"),
    literal("cse-file"), literal("cse-file-system"), literal("default-settings"), literal("dell-component"),
    literal("dell-dvar-entry"), literal("dell-dvar-store"), literal("dell-ecc-table"), literal("dell-hash-table"),
    literal("dell-hash-table-entry"), literal("dell-record-table"), literal("dell-sist-block"),
    literal("dell-volume-hash-table"), literal("dell-volume-hash-table-entry"), literal("dell-wlan-firmware"),
    literal("directory-region"), literal("directory-table"), literal("directory-table-entry"), literal("dstr-page"),
    literal("elf-headers"), literal("elf-segment"), literal("embedded-controller-firmware"), literal("evsa-entry"),
    literal("evsa-store"), literal("executable-image"), literal("fasr-manifest"), literal("fdc-store"), literal("file"),
    literal("flash-descriptor"), literal("fmp-payload"), literal("fpt-entry"), literal("fpt-partition"),
    literal("fpt-store"), literal("free-space"), literal("fsp-info-header"), literal("fsp-manifest"),
    literal("fsp-settings"), literal("ftw-store"), literal("fujitsu-flash-map"), literal("fujitsu-flash-map-entry"),
    literal("fujitsu-packed-data"), literal("gpnv-block"), literal("gpnv-store"), literal("hp-boot-block"),
    literal("hp-boot-copy-mark"), literal("hp-copy-table"), literal("hp-flash-log"), literal("hp-hash-table"),
    literal("hp-hash-table-entry"), literal("hp-hash-table-signature"), literal("hp-range-table"),
    literal("hp-range-table-entry"), literal("hp-rom-layout"), literal("hp-rom-layout-entry"),
    literal("hp-signature-page"), literal("hp-version-block"), literal("hp-volume-block"),
    literal("hp-volume-signature"), literal("ifwi-header"), literal("ifwi-partition"), literal("image"),
    literal("image-descriptor"), literal("imd-directory"), literal("imd-record"), literal("insyde-dmi-entry"),
    literal("insyde-dmi-store"), literal("insyde-flash-device-map-entry"), literal("insyde-flash-device-map-store"),
    literal("insyde-software-list"), literal("insyde-stored-file"), literal("insyde-version-table"),
    literal("intel-acm"), literal("intel-fit"), literal("intel-fit-entry"), literal("intel-microcode"),
    literal("keyboard-controller-firmware"), literal("lenovo-area"), literal("lenovo-area-table"),
    literal("lenovo-area-table-entry"), literal("lenovo-flash-map"), literal("lenovo-flash-map-entry"),
    literal("lenovo-tcpa-block"), literal("lenovo-tcpa-record"), literal("lenovo-tpm-firmware"), literal("lenovo-vpd"),
    literal("lenv-entry"), literal("lenv-store"), literal("me-manifest-entry"), literal("me-module"),
    literal("me-partition"), literal("nsdb-entry"), literal("nsdb-store"), literal("nvar-entry"),
    literal("nvar-guid-store"), literal("option-rom"), literal("padding"), literal("pcd-database"),
    literal("pfr-block"), literal("pfr-block-entry"), literal("phoenix-block-directory"), literal("phoenix-cmos-map"),
    literal("phoenix-cmos-variable"), literal("phoenix-flash-directory"), literal("phoenix-flash-directory-entry"),
    literal("phoenix-flash-map-entry"), literal("phoenix-flash-map-store"), literal("phoenix-variable-entry"),
    literal("phoenix-variable-store"), literal("picture"), literal("picture-list"), literal("platform-boot-policy"),
    literal("power-unit-firmware"), literal("ppam-manifest"), literal("ppam-module"), literal("psp-file"),
    literal("public-key"), literal("qualcomm-hash-segment"), literal("qualcomm-image"), literal("region"),
    literal("section"), literal("secure-boot-keys"), literal("signature-list"), literal("slic-data"),
    literal("smbios-structure"), literal("smbios-table"), literal("sony-picture"), literal("sound"),
    literal("startup-ap-data-entry"), literal("super-io-firmware"), literal("surface-region-list"),
    literal("surface-region-list-entry"), literal("sysf-entry"), literal("sysf-store"), literal("thunderbolt-firmware"),
    literal("usb-controller-firmware"), literal("usbc-controller-firmware"), literal("var2-entry"),
    literal("var2-store"), literal("vboot-block"), literal("vboot-gbb"), literal("video-bios-table"), literal("volume"),
    literal("volume-template"), literal("vss-entry"), literal("vss-store"), literal("vss2-store")
}};

constexpr std::array<View<char>, 4> VARIABLE_CHANGE_NAMES = {{
    literal("deleted"), literal("missing"), literal("read"), literal("written")
}};

constexpr std::array<View<char>, 3> VERDICT_NAMES = {{
    literal("invalid"), literal("not-verified"), literal("valid")
}};

constexpr std::array<View<char>, 3> WHAT_NAMES = {{
    literal("entry"), literal("handler"), literal("notification")
}};

constexpr std::array<View<char>, 2> WHERE_NAMES = {{
    literal("buffer"), literal("outside")
}};

constexpr std::array<TypeFacts, 196> TYPE_FACTS = {{
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfAcpiTable},
    {true, false, false, false, true, ItemKind::Microcode, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfAmiBootGuardSettings},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfAmiDmiStore},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfAmiHashedRomLayoutEntry},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfAmiHashedRomLayoutEntry},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfBiosInfoEntry},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfCapsule},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfCbfsFile},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfCbfsPayloadSegment},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfChipsetFirmware},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfControllerBiosVersion},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfControllerBiosVersion},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfControllerBiosVersion},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfChipsetFirmware},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfControllerBiosVersion},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfControllerBiosVersion},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfCpdPartition},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfDellDvarEntry},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfDirectoryRegion},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfDirectoryTable},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfDirectoryTableEntry},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfChipsetFirmware},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfEvsaEntry},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfExecutableImage},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, true, true, false, ItemKind::File, List::SubtypeOfFile},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfFlashDescriptor},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfFptEntry},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfFptPartition},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfAmiBootGuardSettings},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfFspInfoHeader},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfFspSettings},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfHpBootBlock},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfAmiBootGuardSettings},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfIfwiPartition},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfImage},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfIntelAcm},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, true, ItemKind::Microcode, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfChipsetFirmware},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfMeManifestEntry},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfMeModule},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfFptPartition},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfNvarEntry},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfPadding},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfPfrBlock},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfPfrBlockEntry},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfAmiHashedRomLayoutEntry},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfPicture},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfChipsetFirmware},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfPpamManifest},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfPspFile},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfRegion},
    {true, true, true, true, false, ItemKind::Section, List::SubtypeOfSection},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfSlicData},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfStartupApDataEntry},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfChipsetFirmware},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfSysfEntry},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfChipsetFirmware},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfChipsetFirmware},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfChipsetFirmware},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfVar2Entry},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, true, false, ItemKind::Volume, List::SubtypeOfVolume},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, true, false, false, false, ItemKind::Other, List::SubtypeOfVssEntry},
    {true, false, false, false, false, ItemKind::Other, List::None},
    {true, false, false, false, false, ItemKind::Other, List::None}
}};
constexpr TypeFacts NO_FACTS = {false, false, false, false, false, ItemKind::Other, List::None};

}  // namespace

NameList names_of(List list) noexcept {
    switch (list) {
    case List::AccessHow: return view_of(ACCESS_HOW_NAMES);
    case List::Amount: return view_of(AMOUNT_NAMES);
    case List::BuildError: return view_of(BUILD_ERROR_NAMES);
    case List::By: return view_of(BY_NAMES);
    case List::Content: return view_of(CONTENT_NAMES);
    case List::Do: return view_of(DO_NAMES);
    case List::Ending: return view_of(ENDING_NAMES);
    case List::Exit: return view_of(EXIT_NAMES);
    case List::How: return view_of(HOW_NAMES);
    case List::InterfaceChange: return view_of(INTERFACE_CHANGE_NAMES);
    case List::Key: return view_of(KEY_NAMES);
    case List::Kind: return view_of(KIND_NAMES);
    case List::Level: return view_of(LEVEL_NAMES);
    case List::ListForm: return view_of(LIST_FORM_NAMES);
    case List::LogResult: return view_of(LOG_RESULT_NAMES);
    case List::Packing: return view_of(PACKING_NAMES);
    case List::Part: return view_of(PART_NAMES);
    case List::Position: return view_of(POSITION_NAMES);
    case List::Reason: return view_of(REASON_NAMES);
    case List::RemarkLevel: return view_of(REMARK_LEVEL_NAMES);
    case List::Risk: return view_of(RISK_NAMES);
    case List::Role: return view_of(ROLE_NAMES);
    case List::SubtypeOfAcpiTable: return view_of(SUBTYPE_OF_ACPI_TABLE_NAMES);
    case List::SubtypeOfAmiBootGuardSettings: return view_of(SUBTYPE_OF_AMI_BOOT_GUARD_SETTINGS_NAMES);
    case List::SubtypeOfAmiDmiStore: return view_of(SUBTYPE_OF_AMI_DMI_STORE_NAMES);
    case List::SubtypeOfAmiHashedRomLayoutEntry: return view_of(SUBTYPE_OF_AMI_HASHED_ROM_LAYOUT_ENTRY_NAMES);
    case List::SubtypeOfBiosInfoEntry: return view_of(SUBTYPE_OF_BIOS_INFO_ENTRY_NAMES);
    case List::SubtypeOfCapsule: return view_of(SUBTYPE_OF_CAPSULE_NAMES);
    case List::SubtypeOfCbfsFile: return view_of(SUBTYPE_OF_CBFS_FILE_NAMES);
    case List::SubtypeOfCbfsPayloadSegment: return view_of(SUBTYPE_OF_CBFS_PAYLOAD_SEGMENT_NAMES);
    case List::SubtypeOfChipsetFirmware: return view_of(SUBTYPE_OF_CHIPSET_FIRMWARE_NAMES);
    case List::SubtypeOfControllerBiosVersion: return view_of(SUBTYPE_OF_CONTROLLER_BIOS_VERSION_NAMES);
    case List::SubtypeOfCpdPartition: return view_of(SUBTYPE_OF_CPD_PARTITION_NAMES);
    case List::SubtypeOfDellDvarEntry: return view_of(SUBTYPE_OF_DELL_DVAR_ENTRY_NAMES);
    case List::SubtypeOfDirectoryRegion: return view_of(SUBTYPE_OF_DIRECTORY_REGION_NAMES);
    case List::SubtypeOfDirectoryTable: return view_of(SUBTYPE_OF_DIRECTORY_TABLE_NAMES);
    case List::SubtypeOfDirectoryTableEntry: return view_of(SUBTYPE_OF_DIRECTORY_TABLE_ENTRY_NAMES);
    case List::SubtypeOfEvsaEntry: return view_of(SUBTYPE_OF_EVSA_ENTRY_NAMES);
    case List::SubtypeOfExecutableImage: return view_of(SUBTYPE_OF_EXECUTABLE_IMAGE_NAMES);
    case List::SubtypeOfFile: return view_of(SUBTYPE_OF_FILE_NAMES);
    case List::SubtypeOfFlashDescriptor: return view_of(SUBTYPE_OF_FLASH_DESCRIPTOR_NAMES);
    case List::SubtypeOfFptEntry: return view_of(SUBTYPE_OF_FPT_ENTRY_NAMES);
    case List::SubtypeOfFptPartition: return view_of(SUBTYPE_OF_FPT_PARTITION_NAMES);
    case List::SubtypeOfFspInfoHeader: return view_of(SUBTYPE_OF_FSP_INFO_HEADER_NAMES);
    case List::SubtypeOfFspSettings: return view_of(SUBTYPE_OF_FSP_SETTINGS_NAMES);
    case List::SubtypeOfHpBootBlock: return view_of(SUBTYPE_OF_HP_BOOT_BLOCK_NAMES);
    case List::SubtypeOfIfwiPartition: return view_of(SUBTYPE_OF_IFWI_PARTITION_NAMES);
    case List::SubtypeOfImage: return view_of(SUBTYPE_OF_IMAGE_NAMES);
    case List::SubtypeOfIntelAcm: return view_of(SUBTYPE_OF_INTEL_ACM_NAMES);
    case List::SubtypeOfMeManifestEntry: return view_of(SUBTYPE_OF_ME_MANIFEST_ENTRY_NAMES);
    case List::SubtypeOfMeModule: return view_of(SUBTYPE_OF_ME_MODULE_NAMES);
    case List::SubtypeOfNvarEntry: return view_of(SUBTYPE_OF_NVAR_ENTRY_NAMES);
    case List::SubtypeOfPadding: return view_of(SUBTYPE_OF_PADDING_NAMES);
    case List::SubtypeOfPfrBlock: return view_of(SUBTYPE_OF_PFR_BLOCK_NAMES);
    case List::SubtypeOfPfrBlockEntry: return view_of(SUBTYPE_OF_PFR_BLOCK_ENTRY_NAMES);
    case List::SubtypeOfPicture: return view_of(SUBTYPE_OF_PICTURE_NAMES);
    case List::SubtypeOfPpamManifest: return view_of(SUBTYPE_OF_PPAM_MANIFEST_NAMES);
    case List::SubtypeOfPspFile: return view_of(SUBTYPE_OF_PSP_FILE_NAMES);
    case List::SubtypeOfRegion: return view_of(SUBTYPE_OF_REGION_NAMES);
    case List::SubtypeOfSection: return view_of(SUBTYPE_OF_SECTION_NAMES);
    case List::SubtypeOfSlicData: return view_of(SUBTYPE_OF_SLIC_DATA_NAMES);
    case List::SubtypeOfStartupApDataEntry: return view_of(SUBTYPE_OF_STARTUP_AP_DATA_ENTRY_NAMES);
    case List::SubtypeOfSysfEntry: return view_of(SUBTYPE_OF_SYSF_ENTRY_NAMES);
    case List::SubtypeOfVar2Entry: return view_of(SUBTYPE_OF_VAR2_ENTRY_NAMES);
    case List::SubtypeOfVolume: return view_of(SUBTYPE_OF_VOLUME_NAMES);
    case List::SubtypeOfVssEntry: return view_of(SUBTYPE_OF_VSS_ENTRY_NAMES);
    case List::Type: return view_of(TYPE_NAMES);
    case List::VariableChange: return view_of(VARIABLE_CHANGE_NAMES);
    case List::Verdict: return view_of(VERDICT_NAMES);
    case List::What: return view_of(WHAT_NAMES);
    case List::Where: return view_of(WHERE_NAMES);
    case List::None: break;
    }
    return NameList();
}

TypeFacts facts_of(Type type) noexcept {
    const std::size_t at = static_cast<std::size_t>(type);
    return at < TYPE_FACTS.size() ? TYPE_FACTS[at] : NO_FACTS;
}

}  // namespace utef
