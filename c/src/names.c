/* SPDX-License-Identifier: BSD-2-Clause */
/* Made by make_names.py from the schema. Do not edit */
#include "names.h"

static const char *const kinds[] = {
    "access", "call", "change", "code", "end", "handler", "hob", "interface", "item", "log", "made-up", "message",
    "module", "note", "problem", "question", "refusal", "remark", "resolved", "service", "start", "state", "variable"
};
const utef_names utef_kinds = {kinds, sizeof kinds / sizeof *kinds};

static const char *const contents[] = {
    "changes", "findings", "outcome", "run", "tree"
};
const utef_names utef_contents = {contents, sizeof contents / sizeof *contents};

static const char *const list_forms[] = {
    "text", "utef"
};
const utef_names utef_list_forms = {list_forms, sizeof list_forms / sizeof *list_forms};

static const char *const exits[] = {
    "done", "ended-otherwise", "no-memory", "nothing-to-change", "open-questions", "refused", "wrong-arguments",
    "wrong-file", "wrong-list"
};
const utef_names utef_exits = {exits, sizeof exits / sizeof *exits};

static const char *const types[] = {
    "absolute-agent", "acpi-table", "amd-microcode", "ami-boot-guard-settings", "ami-dmi-entry", "ami-dmi-store",
    "ami-firmware-id", "ami-hashed-rom-layout", "ami-hashed-rom-layout-entry", "ami-microcode-table", "ami-rom-layout",
    "ami-rom-layout-entry", "ami-sign-on", "apcb-block", "apcb-entry", "apcb-group", "aptio-capsule-header",
    "asus-backup-store", "bios-guard-script", "bios-id", "bios-info-entry", "bios-info-table", "boot-guard-boot-policy",
    "boot-guard-key-manifest", "boot-policy-element", "bpdt-entry", "bpdt-partition", "bpdt-store", "capsule",
    "cbfs-file", "cbfs-file-system", "cbfs-payload-segment", "certificate", "chipset-firmware", "cmdb-store",
    "controller-bios-version", "controller-directory", "controller-directory-entry", "controller-firmware",
    "controller-manifest", "controller-range-list", "coreboot-archive", "coreboot-archive-file", "coreboot-flash-map",
    "coreboot-flash-map-area", "cpd-entry", "cpd-extension", "cpd-extension-entry", "cpd-partition", "cpd-store",
    "cpd-version", "cse-file", "cse-file-system", "default-settings", "dell-component", "dell-dvar-entry",
    "dell-dvar-store", "dell-ecc-table", "dell-hash-table", "dell-hash-table-entry", "dell-record-table",
    "dell-sist-block", "dell-volume-hash-table", "dell-volume-hash-table-entry", "dell-wlan-firmware",
    "directory-region", "directory-table", "directory-table-entry", "dstr-page", "elf-headers", "elf-segment",
    "embedded-controller-firmware", "evsa-entry", "evsa-store", "executable-image", "fasr-manifest", "fdc-store",
    "file", "flash-descriptor", "fmp-payload", "fpt-entry", "fpt-partition", "fpt-store", "free-space",
    "fsp-info-header", "fsp-manifest", "fsp-settings", "ftw-store", "fujitsu-flash-map", "fujitsu-flash-map-entry",
    "fujitsu-packed-data", "gpnv-block", "gpnv-store", "hp-boot-block", "hp-boot-copy-mark", "hp-copy-table",
    "hp-flash-log", "hp-hash-table", "hp-hash-table-entry", "hp-hash-table-signature", "hp-range-table",
    "hp-range-table-entry", "hp-rom-layout", "hp-rom-layout-entry", "hp-signature-page", "hp-version-block",
    "hp-volume-block", "hp-volume-signature", "ifwi-header", "ifwi-partition", "image", "image-descriptor",
    "imd-directory", "imd-record", "insyde-dmi-entry", "insyde-dmi-store", "insyde-flash-device-map-entry",
    "insyde-flash-device-map-store", "insyde-software-list", "insyde-stored-file", "insyde-version-table", "intel-acm",
    "intel-fit", "intel-fit-entry", "intel-microcode", "keyboard-controller-firmware", "lenovo-area",
    "lenovo-area-table", "lenovo-area-table-entry", "lenovo-flash-map", "lenovo-flash-map-entry", "lenovo-tcpa-block",
    "lenovo-tcpa-record", "lenovo-tpm-firmware", "lenovo-vpd", "lenv-entry", "lenv-store", "me-manifest-entry",
    "me-module", "me-partition", "nsdb-entry", "nsdb-store", "nvar-entry", "nvar-guid-store", "option-rom", "padding",
    "pcd-database", "pfr-block", "pfr-block-entry", "phoenix-block-directory", "phoenix-cmos-map",
    "phoenix-cmos-variable", "phoenix-flash-directory", "phoenix-flash-directory-entry", "phoenix-flash-map-entry",
    "phoenix-flash-map-store", "phoenix-variable-entry", "phoenix-variable-store", "picture", "picture-list",
    "platform-boot-policy", "power-unit-firmware", "ppam-manifest", "ppam-module", "psp-file", "public-key",
    "qualcomm-hash-segment", "qualcomm-image", "region", "section", "secure-boot-keys", "signature-list", "slic-data",
    "smbios-structure", "smbios-table", "sony-picture", "sound", "startup-ap-data-entry", "super-io-firmware",
    "surface-region-list", "surface-region-list-entry", "sysf-entry", "sysf-store", "thunderbolt-firmware",
    "usb-controller-firmware", "usbc-controller-firmware", "var2-entry", "var2-store", "vboot-block", "vboot-gbb",
    "video-bios-table", "volume", "volume-template", "vss-entry", "vss-store", "vss2-store"
};
const utef_names utef_types = {types, sizeof types / sizeof *types};

static const char *const packings[] = {
    "brotli", "chunks", "efi11", "gzip", "huffman", "lz4", "lzma", "lzma-intel-legacy", "lzma-split-code", "lzma-x86",
    "tiano", "unknown", "xor", "xz", "zlib", "zstd"
};
const utef_names utef_packings = {packings, sizeof packings / sizeof *packings};

static const char *const amounts[] = {
    "full", "partial"
};
const utef_names utef_amounts = {amounts, sizeof amounts / sizeof *amounts};

static const char *const covers[] = {
    "hash", "signature"
};
const utef_names utef_covers = {covers, sizeof covers / sizeof *covers};

static const char *const verdicts[] = {
    "invalid", "not-verified", "valid"
};
const utef_names utef_verdicts = {verdicts, sizeof verdicts / sizeof *verdicts};

static const char *const levels[] = {
    "error", "info", "warning"
};
const utef_names utef_levels = {levels, sizeof levels / sizeof *levels};

static const char *const remark_levels[] = {
    "error", "info"
};
const utef_names utef_remark_levels = {remark_levels, sizeof remark_levels / sizeof *remark_levels};

static const char *const dos[] = {
    "insert", "keep", "patch", "remove", "replace"
};
const utef_names utef_dos = {dos, sizeof dos / sizeof *dos};

static const char *const parts[] = {
    "body"
};
const utef_names utef_parts = {parts, sizeof parts / sizeof *parts};

static const char *const positions[] = {
    "after", "before", "into"
};
const utef_names utef_positions = {positions, sizeof positions / sizeof *positions};

static const char *const regions[] = {
    "bios", "bios-l1", "bios-l2", "bios2", "descriptor", "dev-exp1", "dev-exp2", "ec", "ese", "gbe", "ie", "imd", "me",
    "microcode", "osse", "padding", "pdr", "psp-l1", "psp-l2", "ptt", "reserved1", "reserved2", "tgbe1", "tgbe2"
};
const utef_names utef_regions = {regions, sizeof regions / sizeof *regions};

static const char *const reasons[] = {
    "build", "container", "new-message", "not-linked", "not-parsed", "other-tree", "pfr-capsule"
};
const utef_names utef_reasons = {reasons, sizeof reasons / sizeof *reasons};

static const char *const errors[] = {
    "has-to-stay", "items-dont-fill", "linked-two-ways", "needs-newer-version", "no-room", "no-such-item",
    "not-packable", "not-placeable", "other-boot-block", "other-size", "other-unpacked-size", "overlapping",
    "overwrites-itself", "places-change", "size-too-large", "unusable-stream"
};
const utef_names utef_errors = {errors, sizeof errors / sizeof *errors};

static const char *const roles[] = {
    "main", "needed"
};
const utef_names utef_roles = {roles, sizeof roles / sizeof *roles};

static const char *const whats[] = {
    "entry", "handler", "notification"
};
const utef_names utef_whats = {whats, sizeof whats / sizeof *whats};

static const char *const endings[] = {
    "exit", "fault", "limit", "loop", "reset", "returned", "waits"
};
const utef_names utef_endings = {endings, sizeof endings / sizeof *endings};

static const char *const interface_changes[] = {
    "called", "found", "installed", "missing", "removed", "stand-in", "unmet", "waited-for"
};
const utef_names utef_interface_changes = {interface_changes, sizeof interface_changes / sizeof *interface_changes};

static const char *const variable_changes[] = {
    "deleted", "missing", "read", "written"
};
const utef_names utef_variable_changes = {variable_changes, sizeof variable_changes / sizeof *variable_changes};

static const char *const hows[] = {
    "any", "gpi", "guid", "io-trap", "power-button", "sleep", "software", "standby-button", "timer", "usb"
};
const utef_names utef_hows = {hows, sizeof hows / sizeof *hows};

static const char *const access_hows[] = {
    "read", "run", "write"
};
const utef_names utef_access_hows = {access_hows, sizeof access_hows / sizeof *access_hows};

static const char *const wheres[] = {
    "buffer", "outside"
};
const utef_names utef_wheres = {wheres, sizeof wheres / sizeof *wheres};

static const char *const subtypes_acpi_table[] = {
    "aml", "data", "facs", "unknown"
};
static const char *const subtypes_ami_boot_guard_settings[] = {
    "backup", "primary", "unknown"
};
static const char *const subtypes_ami_dmi_store[] = {
    "four-byte-records", "nine-byte-records", "seven-byte-records", "six-byte-records", "unknown"
};
static const char *const subtypes_ami_hashed_rom_layout_entry[] = {
    "data", "unknown", "volume"
};
static const char *const subtypes_bios_info_entry[] = {
    "acm", "ibb", "manifest", "microcode", "not-in-fit", "policy", "post-ibb", "unknown", "unused"
};
static const char *const subtypes_capsule[] = {
    "aptio-signed", "aptio-unsigned", "toshiba", "uefi", "unknown"
};
static const char *const subtypes_cbfs_file[] = {
    "amd-firmware", "boot-block", "boot-splash", "cache", "cmos-default", "cmos-layout", "deleted", "efi", "empty",
    "fit-payload", "fsp", "intel-fit", "master-header", "mbi", "microcode", "mma", "mrc", "mrc-cache", "old-stage",
    "option-rom", "payload", "raw", "spd", "stage", "structure", "unknown", "vsa"
};
static const char *const subtypes_cbfs_payload_segment[] = {
    "code", "data", "unknown"
};
static const char *const subtypes_chipset_firmware[] = {
    "amd", "asus", "cypress", "ene", "hp", "huawei", "infineon", "insyde", "intel", "ite", "loader", "microchip",
    "nuvoton", "page", "parade", "part", "parts", "smsc", "ti", "unknown"
};
static const char *const subtypes_controller_bios_version[] = {
    "microchip", "unknown"
};
static const char *const subtypes_cpd_partition[] = {
    "code", "key", "manifest", "metadata", "unknown"
};
static const char *const subtypes_dell_dvar_entry[] = {
    "invalid", "name-id", "name-string", "namespace-guid", "unknown"
};
static const char *const subtypes_directory_region[] = {
    "bios-l1", "bios-l2", "psp-l1", "psp-l2", "unknown"
};
static const char *const subtypes_directory_table[] = {
    "bios", "combo", "firmware-entry", "ish", "psp", "unknown"
};
static const char *const subtypes_directory_table_entry[] = {
    "bios", "combo", "psp", "unknown"
};
static const char *const subtypes_evsa_entry[] = {
    "data", "guid", "invalid", "name", "unknown"
};
static const char *const subtypes_executable_image[] = {
    "pe32", "te", "unknown"
};
static const char *const subtypes_file[] = {
    "application", "combined-pei-dxe", "combined-smm-dxe", "dxe-core", "dxe-driver", "freeform", "mm-standalone-core",
    "mm-standalone-module", "pad", "pei-core", "pei-module", "phoenix-flash-code", "raw", "sec-core", "smm-core",
    "smm-module", "unknown", "volume-image"
};
static const char *const subtypes_flash_descriptor[] = {
    "backup", "main", "spare", "unknown"
};
static const char *const subtypes_fpt_entry[] = {
    "invalid", "unknown", "valid"
};
static const char *const subtypes_fpt_partition[] = {
    "code", "data", "effs", "generic", "glut", "nvram", "one", "unknown", "zero"
};
static const char *const subtypes_fsp_info_header[] = {
    "fsp-m", "fsp-o", "fsp-s", "fsp-t", "unknown", "whole"
};
static const char *const subtypes_fsp_settings[] = {
    "fsp-m", "fsp-s", "fsp-t", "unknown"
};
static const char *const subtypes_hp_boot_block[] = {
    "backup", "signature", "unknown"
};
static const char *const subtypes_ifwi_partition[] = {
    "boot", "data", "unknown"
};
static const char *const subtypes_image[] = {
    "amd", "intel", "me-update", "uefi", "unknown"
};
static const char *const subtypes_intel_acm[] = {
    "boot-guard", "startup", "txt", "unknown"
};
static const char *const subtypes_me_manifest_entry[] = {
    "extension", "module", "unknown"
};
static const char *const subtypes_me_module[] = {
    "chunk-table", "code", "huffman-data", "manifest", "unknown"
};
static const char *const subtypes_nvar_entry[] = {
    "data", "full", "invalid", "invalid-link", "link", "unknown"
};
static const char *const subtypes_padding[] = {
    "data", "one", "unknown", "zero"
};
static const char *const subtypes_pfr_block[] = {
    "attestation-manifest", "bmc-capsule", "bmc-manifest", "controller-capsule", "platform-manifest", "unknown",
    "update-capsule", "volume-manifest"
};
static const char *const subtypes_pfr_block_entry[] = {
    "definition", "measurement", "unknown", "update-pages"
};
static const char *const subtypes_picture[] = {
    "bmp", "gif", "jpeg", "pcx", "png", "tga", "unknown", "webp"
};
static const char *const subtypes_ppam_manifest[] = {
    "signed", "unknown", "unsigned"
};
static const char *const subtypes_psp_file[] = {
    "any", "bios", "psp", "unknown", "unlisted"
};
static const char *const subtypes_region[] = {
    "bios", "bios-l1", "bios-l2", "bios2", "descriptor", "dev-exp1", "dev-exp2", "ec", "ese", "gbe", "ie", "imd", "me",
    "microcode", "osse", "padding", "pdr", "psp-l1", "psp-l2", "ptt", "reserved1", "reserved2", "tgbe1", "tgbe2",
    "unknown"
};
static const char *const subtypes_section[] = {
    "16-bit", "compressed", "disposable", "dxe-depex", "freeform-guid", "guid-defined", "insyde-postcode", "mm-depex",
    "pe32", "pei-depex", "phoenix-code-reference", "phoenix-pe32", "phoenix-postcode", "pic", "raw", "te", "ui",
    "unknown", "version", "volume-image"
};
static const char *const subtypes_slic_data[] = {
    "marker", "pubkey", "unknown"
};
static const char *const subtypes_startup_ap_data_entry[] = {
    "unknown", "x86-128k"
};
static const char *const subtypes_sysf_entry[] = {
    "invalid", "normal", "unknown"
};
static const char *const subtypes_var2_entry[] = {
    "group", "unknown", "variable"
};
static const char *const subtypes_volume[] = {
    "apple-microcode", "ffs2", "ffs3", "nvram", "phoenix", "unknown"
};
static const char *const subtypes_vss_entry[] = {
    "apple", "auth", "intel", "invalid", "standard", "unknown"
};

static const char *const none[] = {""};
#define OF(list) {list, sizeof list / sizeof *list}

static const utef_type all_types[] = {
    {{none, 0}, HAS_RULES, 0}, /* absolute-agent */
    {OF(subtypes_acpi_table), HAS_RULES | HAS_SUBTYPE, 0}, /* acpi-table */
    {{none, 0}, HAS_RULES | HAS_MICROCODE, IS_MICROCODE}, /* amd-microcode */
    {OF(subtypes_ami_boot_guard_settings), HAS_RULES | HAS_SUBTYPE, 0}, /* ami-boot-guard-settings */
    {{none, 0}, HAS_RULES, 0}, /* ami-dmi-entry */
    {OF(subtypes_ami_dmi_store), HAS_RULES | HAS_SUBTYPE, 0}, /* ami-dmi-store */
    {{none, 0}, HAS_RULES, 0}, /* ami-firmware-id */
    {{none, 0}, HAS_RULES, 0}, /* ami-hashed-rom-layout */
    {OF(subtypes_ami_hashed_rom_layout_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* ami-hashed-rom-layout-entry */
    {{none, 0}, HAS_RULES, 0}, /* ami-microcode-table */
    {{none, 0}, HAS_RULES, 0}, /* ami-rom-layout */
    {OF(subtypes_ami_hashed_rom_layout_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* ami-rom-layout-entry */
    {{none, 0}, HAS_RULES, 0}, /* ami-sign-on */
    {{none, 0}, HAS_RULES, 0}, /* apcb-block */
    {{none, 0}, HAS_RULES, 0}, /* apcb-entry */
    {{none, 0}, HAS_RULES, 0}, /* apcb-group */
    {{none, 0}, HAS_RULES, 0}, /* aptio-capsule-header */
    {{none, 0}, HAS_RULES, 0}, /* asus-backup-store */
    {{none, 0}, HAS_RULES, 0}, /* bios-guard-script */
    {{none, 0}, HAS_RULES, 0}, /* bios-id */
    {OF(subtypes_bios_info_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* bios-info-entry */
    {{none, 0}, HAS_RULES, 0}, /* bios-info-table */
    {{none, 0}, HAS_RULES, 0}, /* boot-guard-boot-policy */
    {{none, 0}, HAS_RULES, 0}, /* boot-guard-key-manifest */
    {{none, 0}, HAS_RULES, 0}, /* boot-policy-element */
    {{none, 0}, HAS_RULES, 0}, /* bpdt-entry */
    {{none, 0}, HAS_RULES, 0}, /* bpdt-partition */
    {{none, 0}, HAS_RULES, 0}, /* bpdt-store */
    {OF(subtypes_capsule), HAS_RULES | HAS_SUBTYPE, 0}, /* capsule */
    {OF(subtypes_cbfs_file), HAS_RULES | HAS_SUBTYPE, 0}, /* cbfs-file */
    {{none, 0}, HAS_RULES, 0}, /* cbfs-file-system */
    {OF(subtypes_cbfs_payload_segment), HAS_RULES | HAS_SUBTYPE, 0}, /* cbfs-payload-segment */
    {{none, 0}, HAS_RULES, 0}, /* certificate */
    {OF(subtypes_chipset_firmware), HAS_RULES | HAS_SUBTYPE, 0}, /* chipset-firmware */
    {{none, 0}, HAS_RULES, 0}, /* cmdb-store */
    {OF(subtypes_controller_bios_version), HAS_RULES | HAS_SUBTYPE, 0}, /* controller-bios-version */
    {OF(subtypes_controller_bios_version), HAS_RULES | HAS_SUBTYPE, 0}, /* controller-directory */
    {OF(subtypes_controller_bios_version), HAS_RULES | HAS_SUBTYPE, 0}, /* controller-directory-entry */
    {OF(subtypes_chipset_firmware), HAS_RULES | HAS_SUBTYPE, 0}, /* controller-firmware */
    {OF(subtypes_controller_bios_version), HAS_RULES | HAS_SUBTYPE, 0}, /* controller-manifest */
    {OF(subtypes_controller_bios_version), HAS_RULES | HAS_SUBTYPE, 0}, /* controller-range-list */
    {{none, 0}, HAS_RULES, 0}, /* coreboot-archive */
    {{none, 0}, HAS_RULES, 0}, /* coreboot-archive-file */
    {{none, 0}, HAS_RULES, 0}, /* coreboot-flash-map */
    {{none, 0}, HAS_RULES, 0}, /* coreboot-flash-map-area */
    {{none, 0}, HAS_RULES, 0}, /* cpd-entry */
    {{none, 0}, HAS_RULES, 0}, /* cpd-extension */
    {{none, 0}, HAS_RULES, 0}, /* cpd-extension-entry */
    {OF(subtypes_cpd_partition), HAS_RULES | HAS_SUBTYPE, 0}, /* cpd-partition */
    {{none, 0}, HAS_RULES, 0}, /* cpd-store */
    {{none, 0}, HAS_RULES, 0}, /* cpd-version */
    {{none, 0}, HAS_RULES, 0}, /* cse-file */
    {{none, 0}, HAS_RULES, 0}, /* cse-file-system */
    {{none, 0}, HAS_RULES, 0}, /* default-settings */
    {{none, 0}, HAS_RULES, 0}, /* dell-component */
    {OF(subtypes_dell_dvar_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* dell-dvar-entry */
    {{none, 0}, HAS_RULES, 0}, /* dell-dvar-store */
    {{none, 0}, HAS_RULES, 0}, /* dell-ecc-table */
    {{none, 0}, HAS_RULES, 0}, /* dell-hash-table */
    {{none, 0}, HAS_RULES, 0}, /* dell-hash-table-entry */
    {{none, 0}, HAS_RULES, 0}, /* dell-record-table */
    {{none, 0}, HAS_RULES, 0}, /* dell-sist-block */
    {{none, 0}, HAS_RULES, 0}, /* dell-volume-hash-table */
    {{none, 0}, HAS_RULES, 0}, /* dell-volume-hash-table-entry */
    {{none, 0}, HAS_RULES, 0}, /* dell-wlan-firmware */
    {OF(subtypes_directory_region), HAS_RULES | HAS_SUBTYPE, 0}, /* directory-region */
    {OF(subtypes_directory_table), HAS_RULES | HAS_SUBTYPE, 0}, /* directory-table */
    {OF(subtypes_directory_table_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* directory-table-entry */
    {{none, 0}, HAS_RULES, 0}, /* dstr-page */
    {{none, 0}, HAS_RULES, 0}, /* elf-headers */
    {{none, 0}, HAS_RULES, 0}, /* elf-segment */
    {OF(subtypes_chipset_firmware), HAS_RULES | HAS_SUBTYPE, 0}, /* embedded-controller-firmware */
    {OF(subtypes_evsa_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* evsa-entry */
    {{none, 0}, HAS_RULES, 0}, /* evsa-store */
    {OF(subtypes_executable_image), HAS_RULES | HAS_SUBTYPE, 0}, /* executable-image */
    {{none, 0}, HAS_RULES, 0}, /* fasr-manifest */
    {{none, 0}, HAS_RULES, 0}, /* fdc-store */
    {OF(subtypes_file), HAS_RULES | HAS_NUMBER | HAS_GUID | HAS_SUBTYPE, IS_FILE}, /* file */
    {OF(subtypes_flash_descriptor), HAS_RULES | HAS_SUBTYPE, 0}, /* flash-descriptor */
    {{none, 0}, HAS_RULES, 0}, /* fmp-payload */
    {OF(subtypes_fpt_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* fpt-entry */
    {OF(subtypes_fpt_partition), HAS_RULES | HAS_SUBTYPE, 0}, /* fpt-partition */
    {OF(subtypes_ami_boot_guard_settings), HAS_RULES | HAS_SUBTYPE, 0}, /* fpt-store */
    {{none, 0}, HAS_RULES, 0}, /* free-space */
    {OF(subtypes_fsp_info_header), HAS_RULES | HAS_SUBTYPE, 0}, /* fsp-info-header */
    {{none, 0}, HAS_RULES, 0}, /* fsp-manifest */
    {OF(subtypes_fsp_settings), HAS_RULES | HAS_SUBTYPE, 0}, /* fsp-settings */
    {{none, 0}, HAS_RULES, 0}, /* ftw-store */
    {{none, 0}, HAS_RULES, 0}, /* fujitsu-flash-map */
    {{none, 0}, HAS_RULES, 0}, /* fujitsu-flash-map-entry */
    {{none, 0}, HAS_RULES, 0}, /* fujitsu-packed-data */
    {{none, 0}, HAS_RULES, 0}, /* gpnv-block */
    {{none, 0}, HAS_RULES, 0}, /* gpnv-store */
    {OF(subtypes_hp_boot_block), HAS_RULES | HAS_SUBTYPE, 0}, /* hp-boot-block */
    {{none, 0}, HAS_RULES, 0}, /* hp-boot-copy-mark */
    {{none, 0}, HAS_RULES, 0}, /* hp-copy-table */
    {{none, 0}, HAS_RULES, 0}, /* hp-flash-log */
    {{none, 0}, HAS_RULES, 0}, /* hp-hash-table */
    {{none, 0}, HAS_RULES, 0}, /* hp-hash-table-entry */
    {{none, 0}, HAS_RULES, 0}, /* hp-hash-table-signature */
    {{none, 0}, HAS_RULES, 0}, /* hp-range-table */
    {{none, 0}, HAS_RULES, 0}, /* hp-range-table-entry */
    {{none, 0}, HAS_RULES, 0}, /* hp-rom-layout */
    {{none, 0}, HAS_RULES, 0}, /* hp-rom-layout-entry */
    {{none, 0}, HAS_RULES, 0}, /* hp-signature-page */
    {{none, 0}, HAS_RULES, 0}, /* hp-version-block */
    {{none, 0}, HAS_RULES, 0}, /* hp-volume-block */
    {{none, 0}, HAS_RULES, 0}, /* hp-volume-signature */
    {OF(subtypes_ami_boot_guard_settings), HAS_RULES | HAS_SUBTYPE, 0}, /* ifwi-header */
    {OF(subtypes_ifwi_partition), HAS_RULES | HAS_SUBTYPE, 0}, /* ifwi-partition */
    {OF(subtypes_image), HAS_RULES | HAS_SUBTYPE, 0}, /* image */
    {{none, 0}, HAS_RULES, 0}, /* image-descriptor */
    {{none, 0}, HAS_RULES, 0}, /* imd-directory */
    {{none, 0}, HAS_RULES, 0}, /* imd-record */
    {{none, 0}, HAS_RULES, 0}, /* insyde-dmi-entry */
    {{none, 0}, HAS_RULES, 0}, /* insyde-dmi-store */
    {{none, 0}, HAS_RULES, 0}, /* insyde-flash-device-map-entry */
    {{none, 0}, HAS_RULES, 0}, /* insyde-flash-device-map-store */
    {{none, 0}, HAS_RULES, 0}, /* insyde-software-list */
    {{none, 0}, HAS_RULES, 0}, /* insyde-stored-file */
    {{none, 0}, HAS_RULES, 0}, /* insyde-version-table */
    {OF(subtypes_intel_acm), HAS_RULES | HAS_SUBTYPE, 0}, /* intel-acm */
    {{none, 0}, HAS_RULES, 0}, /* intel-fit */
    {{none, 0}, HAS_RULES, 0}, /* intel-fit-entry */
    {{none, 0}, HAS_RULES | HAS_MICROCODE, IS_MICROCODE}, /* intel-microcode */
    {OF(subtypes_chipset_firmware), HAS_RULES | HAS_SUBTYPE, 0}, /* keyboard-controller-firmware */
    {{none, 0}, HAS_RULES, 0}, /* lenovo-area */
    {{none, 0}, HAS_RULES, 0}, /* lenovo-area-table */
    {{none, 0}, HAS_RULES, 0}, /* lenovo-area-table-entry */
    {{none, 0}, HAS_RULES, 0}, /* lenovo-flash-map */
    {{none, 0}, HAS_RULES, 0}, /* lenovo-flash-map-entry */
    {{none, 0}, HAS_RULES, 0}, /* lenovo-tcpa-block */
    {{none, 0}, HAS_RULES, 0}, /* lenovo-tcpa-record */
    {{none, 0}, HAS_RULES, 0}, /* lenovo-tpm-firmware */
    {{none, 0}, HAS_RULES, 0}, /* lenovo-vpd */
    {{none, 0}, HAS_RULES, 0}, /* lenv-entry */
    {{none, 0}, HAS_RULES, 0}, /* lenv-store */
    {OF(subtypes_me_manifest_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* me-manifest-entry */
    {OF(subtypes_me_module), HAS_RULES | HAS_SUBTYPE, 0}, /* me-module */
    {OF(subtypes_fpt_partition), HAS_RULES | HAS_SUBTYPE, 0}, /* me-partition */
    {{none, 0}, HAS_RULES, 0}, /* nsdb-entry */
    {{none, 0}, HAS_RULES, 0}, /* nsdb-store */
    {OF(subtypes_nvar_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* nvar-entry */
    {{none, 0}, HAS_RULES, 0}, /* nvar-guid-store */
    {{none, 0}, HAS_RULES, 0}, /* option-rom */
    {OF(subtypes_padding), HAS_RULES | HAS_SUBTYPE, 0}, /* padding */
    {{none, 0}, HAS_RULES, 0}, /* pcd-database */
    {OF(subtypes_pfr_block), HAS_RULES | HAS_SUBTYPE, 0}, /* pfr-block */
    {OF(subtypes_pfr_block_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* pfr-block-entry */
    {{none, 0}, HAS_RULES, 0}, /* phoenix-block-directory */
    {{none, 0}, HAS_RULES, 0}, /* phoenix-cmos-map */
    {{none, 0}, HAS_RULES, 0}, /* phoenix-cmos-variable */
    {{none, 0}, HAS_RULES, 0}, /* phoenix-flash-directory */
    {{none, 0}, HAS_RULES, 0}, /* phoenix-flash-directory-entry */
    {OF(subtypes_ami_hashed_rom_layout_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* phoenix-flash-map-entry */
    {{none, 0}, HAS_RULES, 0}, /* phoenix-flash-map-store */
    {{none, 0}, HAS_RULES, 0}, /* phoenix-variable-entry */
    {{none, 0}, HAS_RULES, 0}, /* phoenix-variable-store */
    {OF(subtypes_picture), HAS_RULES | HAS_SUBTYPE, 0}, /* picture */
    {{none, 0}, HAS_RULES, 0}, /* picture-list */
    {{none, 0}, HAS_RULES, 0}, /* platform-boot-policy */
    {OF(subtypes_chipset_firmware), HAS_RULES | HAS_SUBTYPE, 0}, /* power-unit-firmware */
    {OF(subtypes_ppam_manifest), HAS_RULES | HAS_SUBTYPE, 0}, /* ppam-manifest */
    {{none, 0}, HAS_RULES, 0}, /* ppam-module */
    {OF(subtypes_psp_file), HAS_RULES | HAS_SUBTYPE, 0}, /* psp-file */
    {{none, 0}, HAS_RULES, 0}, /* public-key */
    {{none, 0}, HAS_RULES, 0}, /* qualcomm-hash-segment */
    {{none, 0}, HAS_RULES, 0}, /* qualcomm-image */
    {OF(subtypes_region), HAS_RULES | HAS_SUBTYPE, 0}, /* region */
    {OF(subtypes_section), HAS_RULES | HAS_NUMBER | HAS_GUID | HAS_SUBTYPE, IS_SECTION}, /* section */
    {{none, 0}, HAS_RULES, 0}, /* secure-boot-keys */
    {{none, 0}, HAS_RULES, 0}, /* signature-list */
    {OF(subtypes_slic_data), HAS_RULES | HAS_SUBTYPE, 0}, /* slic-data */
    {{none, 0}, HAS_RULES, 0}, /* smbios-structure */
    {{none, 0}, HAS_RULES, 0}, /* smbios-table */
    {{none, 0}, HAS_RULES, 0}, /* sony-picture */
    {{none, 0}, HAS_RULES, 0}, /* sound */
    {OF(subtypes_startup_ap_data_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* startup-ap-data-entry */
    {OF(subtypes_chipset_firmware), HAS_RULES | HAS_SUBTYPE, 0}, /* super-io-firmware */
    {{none, 0}, HAS_RULES, 0}, /* surface-region-list */
    {{none, 0}, HAS_RULES, 0}, /* surface-region-list-entry */
    {OF(subtypes_sysf_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* sysf-entry */
    {{none, 0}, HAS_RULES, 0}, /* sysf-store */
    {OF(subtypes_chipset_firmware), HAS_RULES | HAS_SUBTYPE, 0}, /* thunderbolt-firmware */
    {OF(subtypes_chipset_firmware), HAS_RULES | HAS_SUBTYPE, 0}, /* usb-controller-firmware */
    {OF(subtypes_chipset_firmware), HAS_RULES | HAS_SUBTYPE, 0}, /* usbc-controller-firmware */
    {OF(subtypes_var2_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* var2-entry */
    {{none, 0}, HAS_RULES, 0}, /* var2-store */
    {{none, 0}, HAS_RULES, 0}, /* vboot-block */
    {{none, 0}, HAS_RULES, 0}, /* vboot-gbb */
    {{none, 0}, HAS_RULES, 0}, /* video-bios-table */
    {OF(subtypes_volume), HAS_RULES | HAS_GUID | HAS_SUBTYPE, IS_VOLUME}, /* volume */
    {{none, 0}, HAS_RULES, 0}, /* volume-template */
    {OF(subtypes_vss_entry), HAS_RULES | HAS_SUBTYPE, 0}, /* vss-entry */
    {{none, 0}, HAS_RULES, 0}, /* vss-store */
    {{none, 0}, HAS_RULES, 0}, /* vss2-store */
};

static const utef_type unknown_type = {{none, 0}, 0, 0};

const utef_type *U_NONNULL utef_type_with(uint32_t number)
{
    return number < utef_types.count ? &all_types[number] : &unknown_type;
}
