// SPDX-License-Identifier: BSD-2-Clause
// The fixed names of the format. make-names.ts writes this file from ../schema/utef.schema.json: don't edit it.

/** What a stream can be about */
export const CONTENTS = ['tree', 'findings', 'changes', 'outcome', 'run'] as const;

/** The forms of a list of changes */
export const LIST_FORMS = ['utef', 'text'] as const;

/** How a program ended */
export const EXITS = [
  'done', 'wrong-arguments', 'wrong-list', 'wrong-file', 'refused', 'open-questions', 'nothing-to-change', 'no-memory',
  'ended-otherwise',
] as const;

/** How the body of an item can be packed */
export const PACKINGS = [
  'efi11', 'tiano', 'lzma', 'lzma-intel-legacy', 'lzma-x86', 'gzip', 'zlib', 'brotli', 'lzma-split-code', 'lz4', 'zstd',
  'xz', 'huffman', 'xor', 'chunks', 'unknown',
] as const;

/** How much of an item is covered */
export const COVERAGE_AMOUNTS = ['partial', 'full'] as const;

/** What covers an item */
export const COVERAGE_KINDS = ['hash', 'signature'] as const;

/** What came of checking it */
export const COVERAGE_RESULTS = ['valid', 'invalid', 'not-verified'] as const;

/** The levels of a message */
export const MESSAGE_LEVELS = ['info', 'warning', 'error'] as const;

/** The levels of a remark */
export const REMARK_LEVELS = ['info', 'error'] as const;

/** What a change does */
export const ACTIONS = ['replace', 'insert', 'remove', 'keep', 'patch'] as const;

/** The parts of an item that can be replaced */
export const PARTS = ['body'] as const;

/** Where something is inserted */
export const POSITIONS = ['before', 'after', 'into'] as const;

/** Why a driver ran */
export const ROLES = ['main', 'needed'] as const;

/** What was called */
export const CALLS = ['entry', 'notification', 'handler'] as const;

/** What happened to a PPI or protocol */
export const INTERFACE_CHANGES = [
  'installed', 'removed', 'found', 'called', 'missing', 'unmet', 'waited-for', 'stand-in',
] as const;

/** What happened to a variable */
export const VARIABLE_CHANGES = ['read', 'missing', 'written', 'deleted'] as const;

/** How memory was accessed */
export const ACCESS_KINDS = ['read', 'write', 'run'] as const;

/** Which memory was accessed */
export const ACCESS_PLACES = ['buffer', 'outside'] as const;

/** The types of items known so far. The four lists behind it say what some of them are */
export const TYPES = [
  'capsule', 'image', 'region', 'padding', 'volume', 'file', 'section', 'free-space', 'vss-store', 'vss2-store',
  'ftw-store', 'fdc-store', 'sysf-store', 'evsa-store', 'phoenix-flash-map-store', 'insyde-flash-device-map-store',
  'dell-dvar-store', 'cmdb-store', 'nvar-guid-store', 'nvar-entry', 'vss-entry', 'sysf-entry', 'evsa-entry',
  'phoenix-flash-map-entry', 'insyde-flash-device-map-entry', 'dell-dvar-entry', 'intel-microcode', 'slic-data',
  'ifwi-header', 'ifwi-partition', 'fpt-store', 'fpt-entry', 'fpt-partition', 'bpdt-store', 'bpdt-entry',
  'bpdt-partition', 'cpd-store', 'cpd-entry', 'cpd-partition', 'cpd-extension', 'cpd-extension-entry',
  'startup-ap-data-entry', 'directory-table', 'directory-table-entry', 'amd-microcode', 'directory-region', 'psp-file',
  'acpi-table', 'flash-descriptor', 'executable-image', 'me-partition', 'intel-acm', 'boot-guard-key-manifest',
  'controller-firmware', 'pfr-block', 'option-rom', 'video-bios-table', 'picture', 'boot-policy-element', 'me-module',
  'me-manifest-entry', 'pfr-block-entry', 'controller-directory', 'controller-directory-entry', 'controller-manifest',
  'controller-range-list', 'controller-bios-version', 'bios-info-table', 'bios-info-entry',
  'embedded-controller-firmware', 'super-io-firmware', 'keyboard-controller-firmware', 'usb-controller-firmware',
  'usbc-controller-firmware', 'chipset-firmware', 'ami-rom-layout', 'ami-rom-layout-entry', 'hp-volume-block',
  'insyde-stored-file', 'insyde-software-list', 'insyde-version-table', 'insyde-dmi-store', 'insyde-dmi-entry',
  'phoenix-flash-directory', 'phoenix-flash-directory-entry', 'phoenix-variable-store', 'phoenix-variable-entry',
  'phoenix-block-directory', 'nsdb-store', 'nsdb-entry', 'fsp-manifest', 'asus-backup-store', 'dell-hash-table',
  'dell-hash-table-entry', 'dell-ecc-table', 'dell-record-table', 'dell-sist-block', 'fujitsu-packed-data',
  'hp-boot-block', 'hp-signature-page', 'hp-copy-table', 'hp-flash-log', 'hp-version-block', 'hp-range-table',
  'hp-range-table-entry', 'hp-rom-layout', 'hp-rom-layout-entry', 'lenv-store', 'lenv-entry', 'lenovo-flash-map',
  'lenovo-flash-map-entry', 'lenovo-area-table', 'lenovo-area-table-entry', 'lenovo-area', 'lenovo-vpd', 'sony-picture',
  'ami-microcode-table', 'boot-guard-boot-policy', 'intel-fit', 'intel-fit-entry', 'platform-boot-policy',
  'fasr-manifest', 'pcd-database', 'fsp-info-header', 'image-descriptor', 'fmp-payload', 'phoenix-cmos-map',
  'phoenix-cmos-variable', 'ami-firmware-id', 'bios-id', 'default-settings', 'surface-region-list',
  'surface-region-list-entry', 'power-unit-firmware', 'imd-directory', 'imd-record', 'absolute-agent', 'smbios-table',
  'smbios-structure', 'ami-dmi-store', 'ami-dmi-entry', 'dell-wlan-firmware', 'aptio-capsule-header', 'fsp-settings',
  'ppam-module', 'ppam-manifest', 'ami-sign-on', 'dell-component', 'volume-template', 'coreboot-flash-map',
  'coreboot-flash-map-area', 'cbfs-file-system', 'cbfs-file', 'cbfs-payload-segment', 'coreboot-archive',
  'coreboot-archive-file', 'sound', 'dell-volume-hash-table', 'dell-volume-hash-table-entry', 'hp-hash-table',
  'hp-hash-table-entry', 'ami-hashed-rom-layout', 'ami-hashed-rom-layout-entry', 'lenovo-tcpa-block',
  'lenovo-tcpa-record', 'bios-guard-script', 'hp-hash-table-signature', 'cse-file-system', 'cse-file', 'vboot-block',
  'vboot-gbb', 'qualcomm-image', 'elf-headers', 'elf-segment', 'qualcomm-hash-segment', 'cpd-version',
  'secure-boot-keys', 'signature-list', 'certificate', 'public-key', 'apcb-block', 'apcb-group', 'apcb-entry',
  'fujitsu-flash-map', 'fujitsu-flash-map-entry', 'lenovo-tpm-firmware', 'dstr-page', 'var2-store', 'var2-entry',
  'picture-list', 'hp-volume-signature', 'gpnv-store', 'gpnv-block', 'hp-boot-copy-mark', 'ami-boot-guard-settings',
  'thunderbolt-firmware',
] as const;

/** The types that are files */
export const FILES = ['file'] as const;

/** The types that are sections */
export const SECTIONS = ['section'] as const;

/** The types that are volumes */
export const VOLUMES = ['volume'] as const;

/** The types that are microcode updates */
export const MICROCODES = ['intel-microcode', 'amd-microcode'] as const;

/** The only types whose fields a reader checks. This list never changes */
export const FIRST_TYPES = [
  'capsule', 'image', 'region', 'padding', 'volume', 'file', 'section', 'free-space', 'vss-store', 'vss2-store',
  'ftw-store', 'fdc-store', 'sysf-store', 'evsa-store', 'phoenix-flash-map-store', 'insyde-flash-device-map-store',
  'dell-dvar-store', 'cmdb-store', 'nvar-guid-store', 'nvar-entry', 'vss-entry', 'sysf-entry', 'evsa-entry',
  'phoenix-flash-map-entry', 'insyde-flash-device-map-entry', 'dell-dvar-entry', 'intel-microcode', 'slic-data',
  'ifwi-header', 'ifwi-partition', 'fpt-store', 'fpt-entry', 'fpt-partition', 'bpdt-store', 'bpdt-entry',
  'bpdt-partition', 'cpd-store', 'cpd-entry', 'cpd-partition', 'cpd-extension', 'cpd-extension-entry',
  'startup-ap-data-entry', 'directory-table', 'directory-table-entry', 'amd-microcode', 'directory-region', 'psp-file',
  'acpi-table', 'flash-descriptor', 'executable-image', 'me-partition', 'intel-acm', 'boot-guard-key-manifest',
  'controller-firmware', 'pfr-block', 'option-rom', 'video-bios-table', 'picture', 'boot-policy-element', 'me-module',
  'me-manifest-entry', 'pfr-block-entry', 'controller-directory', 'controller-directory-entry', 'controller-manifest',
  'controller-range-list', 'controller-bios-version', 'bios-info-table', 'bios-info-entry',
  'embedded-controller-firmware', 'super-io-firmware', 'keyboard-controller-firmware', 'usb-controller-firmware',
  'usbc-controller-firmware', 'chipset-firmware', 'ami-rom-layout', 'ami-rom-layout-entry', 'hp-volume-block',
  'insyde-stored-file', 'insyde-software-list', 'insyde-version-table', 'insyde-dmi-store', 'insyde-dmi-entry',
  'phoenix-flash-directory', 'phoenix-flash-directory-entry', 'phoenix-variable-store', 'phoenix-variable-entry',
  'phoenix-block-directory', 'nsdb-store', 'nsdb-entry', 'fsp-manifest', 'asus-backup-store', 'dell-hash-table',
  'dell-hash-table-entry', 'dell-ecc-table', 'dell-record-table', 'dell-sist-block', 'fujitsu-packed-data',
  'hp-boot-block', 'hp-signature-page', 'hp-copy-table', 'hp-flash-log', 'hp-version-block', 'hp-range-table',
  'hp-range-table-entry', 'hp-rom-layout', 'hp-rom-layout-entry', 'lenv-store', 'lenv-entry', 'lenovo-flash-map',
  'lenovo-flash-map-entry', 'lenovo-area-table', 'lenovo-area-table-entry', 'lenovo-area', 'lenovo-vpd', 'sony-picture',
  'ami-microcode-table', 'boot-guard-boot-policy', 'intel-fit', 'intel-fit-entry', 'platform-boot-policy',
  'fasr-manifest', 'pcd-database', 'fsp-info-header', 'image-descriptor', 'fmp-payload', 'phoenix-cmos-map',
  'phoenix-cmos-variable', 'ami-firmware-id', 'bios-id', 'default-settings', 'surface-region-list',
  'surface-region-list-entry', 'power-unit-firmware', 'imd-directory', 'imd-record', 'absolute-agent', 'smbios-table',
  'smbios-structure', 'ami-dmi-store', 'ami-dmi-entry', 'dell-wlan-firmware', 'aptio-capsule-header', 'fsp-settings',
  'ppam-module', 'ppam-manifest', 'ami-sign-on', 'dell-component', 'volume-template', 'coreboot-flash-map',
  'coreboot-flash-map-area', 'cbfs-file-system', 'cbfs-file', 'cbfs-payload-segment', 'coreboot-archive',
  'coreboot-archive-file', 'sound', 'dell-volume-hash-table', 'dell-volume-hash-table-entry', 'hp-hash-table',
  'hp-hash-table-entry', 'ami-hashed-rom-layout', 'ami-hashed-rom-layout-entry', 'lenovo-tcpa-block',
  'lenovo-tcpa-record', 'bios-guard-script', 'hp-hash-table-signature', 'cse-file-system', 'cse-file', 'vboot-block',
  'vboot-gbb', 'qualcomm-image', 'elf-headers', 'elf-segment', 'qualcomm-hash-segment', 'cpd-version',
  'secure-boot-keys', 'signature-list', 'certificate', 'public-key', 'apcb-block', 'apcb-group', 'apcb-entry',
  'fujitsu-flash-map', 'fujitsu-flash-map-entry', 'lenovo-tpm-firmware', 'dstr-page', 'var2-store', 'var2-entry',
  'picture-list', 'hp-volume-signature', 'gpnv-store', 'gpnv-block', 'hp-boot-copy-mark', 'ami-boot-guard-settings',
  'thunderbolt-firmware',
] as const;

/** Those that always have a subtype. This list never changes */
export const FIRST_TYPES_WITH_SUBTYPE = [
  'capsule', 'image', 'region', 'padding', 'volume', 'file', 'section', 'nvar-entry', 'vss-entry', 'sysf-entry',
  'evsa-entry', 'phoenix-flash-map-entry', 'dell-dvar-entry', 'slic-data', 'ifwi-header', 'ifwi-partition', 'fpt-store',
  'fpt-entry', 'fpt-partition', 'cpd-partition', 'startup-ap-data-entry', 'directory-table', 'directory-table-entry',
  'directory-region', 'psp-file', 'acpi-table', 'flash-descriptor', 'executable-image', 'me-partition', 'intel-acm',
  'controller-firmware', 'pfr-block', 'picture', 'me-module', 'me-manifest-entry', 'pfr-block-entry',
  'controller-directory', 'controller-directory-entry', 'controller-manifest', 'controller-range-list',
  'controller-bios-version', 'bios-info-entry', 'embedded-controller-firmware', 'super-io-firmware',
  'keyboard-controller-firmware', 'usb-controller-firmware', 'usbc-controller-firmware', 'chipset-firmware',
  'ami-rom-layout-entry', 'hp-boot-block', 'fsp-info-header', 'power-unit-firmware', 'ami-dmi-store', 'fsp-settings',
  'ppam-manifest', 'cbfs-file', 'cbfs-payload-segment', 'ami-hashed-rom-layout-entry', 'var2-entry',
  'ami-boot-guard-settings', 'thunderbolt-firmware',
] as const;

/** The regions that a change can name */
export const REGIONS = [
  'descriptor', 'bios', 'me', 'gbe', 'pdr', 'dev-exp1', 'bios2', 'microcode', 'ec', 'dev-exp2', 'ie', 'tgbe1', 'tgbe2',
  'reserved1', 'reserved2', 'ptt', 'osse', 'padding', 'ese', 'imd', 'psp-l1', 'psp-l2', 'bios-l1', 'bios-l2',
] as const;

/** The types that have subtypes, each with the names of those known so far */
export const SUBTYPES: readonly (readonly [type: (typeof TYPES)[number], subtypes: readonly string[]])[] = [
  ['capsule', ['aptio-signed', 'aptio-unsigned', 'uefi', 'toshiba', 'unknown']],
  ['image', ['intel', 'uefi', 'amd', 'me-update', 'unknown']],
  ['region', [
    'descriptor', 'bios', 'me', 'gbe', 'pdr', 'dev-exp1', 'bios2', 'microcode', 'ec', 'dev-exp2', 'ie', 'tgbe1',
    'tgbe2', 'reserved1', 'reserved2', 'ptt', 'osse', 'padding', 'ese', 'imd', 'psp-l1', 'psp-l2', 'bios-l1', 'bios-l2',
    'unknown',
  ]],
  ['padding', ['zero', 'one', 'data', 'unknown']],
  ['volume', ['unknown', 'ffs2', 'ffs3', 'nvram', 'apple-microcode', 'phoenix']],
  ['file', [
    'raw', 'freeform', 'sec-core', 'pei-core', 'dxe-core', 'pei-module', 'dxe-driver', 'combined-pei-dxe',
    'application', 'smm-module', 'volume-image', 'combined-smm-dxe', 'smm-core', 'mm-standalone-module',
    'mm-standalone-core', 'phoenix-flash-code', 'pad', 'unknown',
  ]],
  ['section', [
    'compressed', 'guid-defined', 'disposable', 'pe32', 'pic', 'te', 'dxe-depex', 'version', 'ui', '16-bit',
    'volume-image', 'freeform-guid', 'raw', 'pei-depex', 'mm-depex', 'insyde-postcode', 'phoenix-postcode',
    'phoenix-pe32', 'phoenix-code-reference', 'unknown',
  ]],
  ['nvar-entry', ['invalid', 'invalid-link', 'link', 'data', 'full', 'unknown']],
  ['vss-entry', ['invalid', 'standard', 'apple', 'auth', 'intel', 'unknown']],
  ['sysf-entry', ['invalid', 'normal', 'unknown']],
  ['evsa-entry', ['invalid', 'unknown', 'guid', 'name', 'data']],
  ['phoenix-flash-map-entry', ['volume', 'data', 'unknown']],
  ['dell-dvar-entry', ['invalid', 'namespace-guid', 'name-id', 'name-string', 'unknown']],
  ['slic-data', ['pubkey', 'marker', 'unknown']],
  ['ifwi-header', ['primary', 'backup', 'unknown']],
  ['ifwi-partition', ['boot', 'data', 'unknown']],
  ['fpt-store', ['primary', 'backup', 'unknown']],
  ['fpt-entry', ['valid', 'invalid', 'unknown']],
  ['fpt-partition', ['code', 'data', 'glut', 'nvram', 'generic', 'effs', 'unknown', 'zero', 'one']],
  ['cpd-partition', ['manifest', 'metadata', 'key', 'code', 'unknown']],
  ['startup-ap-data-entry', ['x86-128k', 'unknown']],
  ['directory-table', ['psp', 'combo', 'bios', 'ish', 'firmware-entry', 'unknown']],
  ['directory-table-entry', ['psp', 'combo', 'bios', 'unknown']],
  ['directory-region', ['psp-l1', 'psp-l2', 'bios-l1', 'bios-l2', 'unknown']],
  ['psp-file', ['psp', 'bios', 'any', 'unlisted', 'unknown']],
  ['acpi-table', ['aml', 'data', 'facs', 'unknown']],
  ['flash-descriptor', ['main', 'backup', 'spare', 'unknown']],
  ['executable-image', ['pe32', 'te', 'unknown']],
  ['me-partition', ['code', 'data', 'glut', 'nvram', 'generic', 'effs', 'unknown', 'zero', 'one']],
  ['intel-acm', ['txt', 'startup', 'boot-guard', 'unknown']],
  ['controller-firmware', [
    'smsc', 'microchip', 'ite', 'ene', 'nuvoton', 'amd', 'huawei', 'hp', 'insyde', 'asus', 'cypress', 'infineon', 'ti',
    'parade', 'intel', 'unknown', 'loader', 'parts', 'part', 'page',
  ]],
  ['pfr-block', [
    'unknown', 'platform-manifest', 'volume-manifest', 'update-capsule', 'attestation-manifest', 'controller-capsule',
    'bmc-manifest', 'bmc-capsule',
  ]],
  ['picture', ['webp', 'gif', 'pcx', 'tga', 'jpeg', 'bmp', 'png', 'unknown']],
  ['me-module', ['manifest', 'chunk-table', 'huffman-data', 'code', 'unknown']],
  ['me-manifest-entry', ['module', 'extension', 'unknown']],
  ['pfr-block-entry', ['definition', 'measurement', 'update-pages', 'unknown']],
  ['controller-directory', ['microchip', 'unknown']],
  ['controller-directory-entry', ['microchip', 'unknown']],
  ['controller-manifest', ['microchip', 'unknown']],
  ['controller-range-list', ['microchip', 'unknown']],
  ['controller-bios-version', ['microchip', 'unknown']],
  ['bios-info-entry', ['unknown', 'ibb', 'post-ibb', 'not-in-fit', 'microcode', 'acm', 'manifest', 'policy', 'unused']],
  ['embedded-controller-firmware', [
    'smsc', 'microchip', 'ite', 'ene', 'nuvoton', 'amd', 'huawei', 'hp', 'insyde', 'asus', 'cypress', 'infineon', 'ti',
    'parade', 'intel', 'unknown', 'loader', 'parts', 'part', 'page',
  ]],
  ['super-io-firmware', [
    'smsc', 'microchip', 'ite', 'ene', 'nuvoton', 'amd', 'huawei', 'hp', 'insyde', 'asus', 'cypress', 'infineon', 'ti',
    'parade', 'intel', 'unknown', 'loader', 'parts', 'part', 'page',
  ]],
  ['keyboard-controller-firmware', [
    'smsc', 'microchip', 'ite', 'ene', 'nuvoton', 'amd', 'huawei', 'hp', 'insyde', 'asus', 'cypress', 'infineon', 'ti',
    'parade', 'intel', 'unknown', 'loader', 'parts', 'part', 'page',
  ]],
  ['usb-controller-firmware', [
    'smsc', 'microchip', 'ite', 'ene', 'nuvoton', 'amd', 'huawei', 'hp', 'insyde', 'asus', 'cypress', 'infineon', 'ti',
    'parade', 'intel', 'unknown', 'loader', 'parts', 'part', 'page',
  ]],
  ['usbc-controller-firmware', [
    'smsc', 'microchip', 'ite', 'ene', 'nuvoton', 'amd', 'huawei', 'hp', 'insyde', 'asus', 'cypress', 'infineon', 'ti',
    'parade', 'intel', 'unknown', 'loader', 'parts', 'part', 'page',
  ]],
  ['chipset-firmware', [
    'smsc', 'microchip', 'ite', 'ene', 'nuvoton', 'amd', 'huawei', 'hp', 'insyde', 'asus', 'cypress', 'infineon', 'ti',
    'parade', 'intel', 'unknown', 'loader', 'parts', 'part', 'page',
  ]],
  ['ami-rom-layout-entry', ['unknown', 'volume', 'data']],
  ['hp-boot-block', ['backup', 'signature', 'unknown']],
  ['fsp-info-header', ['unknown', 'whole', 'fsp-t', 'fsp-m', 'fsp-s', 'fsp-o']],
  ['power-unit-firmware', [
    'smsc', 'microchip', 'ite', 'ene', 'nuvoton', 'amd', 'huawei', 'hp', 'insyde', 'asus', 'cypress', 'infineon', 'ti',
    'parade', 'intel', 'unknown', 'loader', 'parts', 'part', 'page',
  ]],
  ['ami-dmi-store', ['four-byte-records', 'six-byte-records', 'seven-byte-records', 'nine-byte-records', 'unknown']],
  ['fsp-settings', ['fsp-t', 'fsp-m', 'fsp-s', 'unknown']],
  ['ppam-manifest', ['signed', 'unsigned', 'unknown']],
  ['cbfs-file', [
    'deleted', 'boot-block', 'master-header', 'cache', 'old-stage', 'stage', 'payload', 'fit-payload', 'option-rom',
    'boot-splash', 'raw', 'vsa', 'mbi', 'microcode', 'intel-fit', 'fsp', 'mrc', 'mma', 'efi', 'structure',
    'amd-firmware', 'cmos-default', 'spd', 'mrc-cache', 'cmos-layout', 'empty', 'unknown',
  ]],
  ['cbfs-payload-segment', ['code', 'data', 'unknown']],
  ['ami-hashed-rom-layout-entry', ['unknown', 'volume', 'data']],
  ['var2-entry', ['group', 'variable', 'unknown']],
  ['ami-boot-guard-settings', ['primary', 'backup', 'unknown']],
  ['thunderbolt-firmware', [
    'smsc', 'microchip', 'ite', 'ene', 'nuvoton', 'amd', 'huawei', 'hp', 'insyde', 'asus', 'cypress', 'infineon', 'ti',
    'parade', 'intel', 'unknown', 'loader', 'parts', 'part', 'page',
  ]],
];
