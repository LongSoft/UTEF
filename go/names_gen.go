// SPDX-License-Identifier: BSD-2-Clause

// Code generated from schema/utef.schema.json by go generate. DO NOT EDIT.

package utef

var namesAccessHow = names("read", "write", "run")

var namesAccessWhere = names("buffer", "outside")

var namesCallEnding = names(
	"returned", "loop", "waits", "fault", "limit", "reset", "exit",
)

var namesCallWhat = names(
	"entry", "notification", "handler",
)

var namesChangeDo = names(
	"replace", "insert", "remove", "keep", "patch",
)

var namesChangePart = names("body")

var namesChangePosition = names("before", "after", "into")

var namesEndExit = names(
	"done", "wrong-arguments", "wrong-list", "wrong-file", "refused", "open-questions",
	"nothing-to-change", "no-memory", "ended-otherwise",
)

var namesFirstType = names(
	"capsule", "image", "region", "padding", "volume", "file", "section", "free-space",
	"vss-store", "vss2-store", "ftw-store", "fdc-store", "sysf-store", "evsa-store",
	"phoenix-flash-map-store", "insyde-flash-device-map-store", "dell-dvar-store",
	"cmdb-store", "nvar-guid-store", "nvar-entry", "vss-entry", "sysf-entry", "evsa-entry",
	"phoenix-flash-map-entry", "insyde-flash-device-map-entry", "dell-dvar-entry",
	"intel-microcode", "slic-data", "ifwi-header", "ifwi-partition", "fpt-store", "fpt-entry",
	"fpt-partition", "bpdt-store", "bpdt-entry", "bpdt-partition", "cpd-store", "cpd-entry",
	"cpd-partition", "cpd-extension", "cpd-extension-entry", "startup-ap-data-entry",
	"directory-table", "directory-table-entry", "amd-microcode", "directory-region",
	"psp-file", "acpi-table", "flash-descriptor", "executable-image", "me-partition",
	"intel-acm", "boot-guard-key-manifest", "controller-firmware", "pfr-block", "option-rom",
	"video-bios-table", "picture", "boot-policy-element", "me-module", "me-manifest-entry",
	"pfr-block-entry", "controller-directory", "controller-directory-entry",
	"controller-manifest", "controller-range-list", "controller-bios-version",
	"bios-info-table", "bios-info-entry", "embedded-controller-firmware", "super-io-firmware",
	"keyboard-controller-firmware", "usb-controller-firmware", "usbc-controller-firmware",
	"chipset-firmware", "ami-rom-layout", "ami-rom-layout-entry", "hp-volume-block",
	"insyde-stored-file", "insyde-software-list", "insyde-version-table", "insyde-dmi-store",
	"insyde-dmi-entry", "phoenix-flash-directory", "phoenix-flash-directory-entry",
	"phoenix-variable-store", "phoenix-variable-entry", "phoenix-block-directory",
	"nsdb-store", "nsdb-entry", "fsp-manifest", "asus-backup-store", "dell-hash-table",
	"dell-hash-table-entry", "dell-ecc-table", "dell-record-table", "dell-sist-block",
	"fujitsu-packed-data", "hp-boot-block", "hp-signature-page", "hp-copy-table",
	"hp-flash-log", "hp-version-block", "hp-range-table", "hp-range-table-entry",
	"hp-rom-layout", "hp-rom-layout-entry", "lenv-store", "lenv-entry", "lenovo-flash-map",
	"lenovo-flash-map-entry", "lenovo-area-table", "lenovo-area-table-entry", "lenovo-area",
	"lenovo-vpd", "sony-picture", "ami-microcode-table", "boot-guard-boot-policy",
	"intel-fit", "intel-fit-entry", "platform-boot-policy", "fasr-manifest", "pcd-database",
	"fsp-info-header", "image-descriptor", "fmp-payload", "phoenix-cmos-map",
	"phoenix-cmos-variable", "ami-firmware-id", "bios-id", "default-settings",
	"surface-region-list", "surface-region-list-entry", "power-unit-firmware",
	"imd-directory", "imd-record", "absolute-agent", "smbios-table", "smbios-structure",
	"ami-dmi-store", "ami-dmi-entry", "dell-wlan-firmware", "aptio-capsule-header",
	"fsp-settings", "ppam-module", "ppam-manifest", "ami-sign-on", "dell-component",
	"volume-template", "coreboot-flash-map", "coreboot-flash-map-area", "cbfs-file-system",
	"cbfs-file", "cbfs-payload-segment", "coreboot-archive", "coreboot-archive-file", "sound",
	"dell-volume-hash-table", "dell-volume-hash-table-entry", "hp-hash-table",
	"hp-hash-table-entry", "ami-hashed-rom-layout", "ami-hashed-rom-layout-entry",
	"lenovo-tcpa-block", "lenovo-tcpa-record", "bios-guard-script", "hp-hash-table-signature",
	"cse-file-system", "cse-file", "vboot-block", "vboot-gbb", "qualcomm-image",
	"elf-headers", "elf-segment", "qualcomm-hash-segment", "cpd-version", "secure-boot-keys",
	"signature-list", "certificate", "public-key", "apcb-block", "apcb-group", "apcb-entry",
	"fujitsu-flash-map", "fujitsu-flash-map-entry", "lenovo-tpm-firmware", "dstr-page",
	"var2-store", "var2-entry", "picture-list", "hp-volume-signature", "gpnv-store",
	"gpnv-block", "hp-boot-copy-mark", "ami-boot-guard-settings", "thunderbolt-firmware",
)

var namesFirstTypeWithSubtype = names(
	"capsule", "image", "region", "padding", "volume", "file", "section", "nvar-entry",
	"vss-entry", "sysf-entry", "evsa-entry", "phoenix-flash-map-entry", "dell-dvar-entry",
	"slic-data", "ifwi-header", "ifwi-partition", "fpt-store", "fpt-entry", "fpt-partition",
	"cpd-partition", "startup-ap-data-entry", "directory-table", "directory-table-entry",
	"directory-region", "psp-file", "acpi-table", "flash-descriptor", "executable-image",
	"me-partition", "intel-acm", "controller-firmware", "pfr-block", "picture", "me-module",
	"me-manifest-entry", "pfr-block-entry", "controller-directory",
	"controller-directory-entry", "controller-manifest", "controller-range-list",
	"controller-bios-version", "bios-info-entry", "embedded-controller-firmware",
	"super-io-firmware", "keyboard-controller-firmware", "usb-controller-firmware",
	"usbc-controller-firmware", "chipset-firmware", "ami-rom-layout-entry", "hp-boot-block",
	"fsp-info-header", "power-unit-firmware", "ami-dmi-store", "fsp-settings",
	"ppam-manifest", "cbfs-file", "cbfs-payload-segment", "ami-hashed-rom-layout-entry",
	"var2-entry", "ami-boot-guard-settings", "thunderbolt-firmware",
)

var namesHandlerHow = names(
	"guid", "any", "software", "sleep", "io-trap", "timer", "gpi", "power-button",
	"standby-button", "usb",
)

var namesInterfaceChange = names(
	"installed", "removed", "found", "called", "missing", "unmet", "waited-for", "stand-in",
)

var namesItemCoverageAmount = names("partial", "full")

var namesItemCoverageBy = names("hash", "signature")

var namesItemCoverageResult = names(
	"valid", "invalid", "not-verified",
)

var namesItemNameRegion = names(
	"descriptor", "bios", "me", "gbe", "pdr", "dev-exp1", "bios2", "microcode", "ec",
	"dev-exp2", "ie", "tgbe1", "tgbe2", "reserved1", "reserved2", "ptt", "osse", "padding",
	"ese", "imd", "psp-l1", "psp-l2", "bios-l1", "bios-l2",
)

var namesItemPacking = names(
	"efi11", "tiano", "lzma", "lzma-intel-legacy", "lzma-x86", "gzip", "zlib", "brotli",
	"lzma-split-code", "lz4", "zstd", "xz", "huffman", "xor", "chunks", "unknown",
)

var namesKind = names(
	"start", "end", "problem", "item", "message", "change", "remark", "resolved", "refusal",
	"question", "note", "log", "module", "call", "interface", "variable", "handler", "access",
	"code", "hob", "service", "made-up", "state",
)

var namesLogResult = names(
	"changed", "not-packed", "copied", "kept", "right-now", "replaced", "packed", "moved",
	"grown", "linked", "inserted", "removed", "not-linked", "unaligned", "renewed", "passed",
	"reordered", "widened", "shrunk", "other-header", "new-version", "stays", "tried",
	"failed", "unchanged",
)

var namesMessageLevel = names("info", "warning", "error")

var namesModuleRole = names("main", "needed")

var namesQuestionRisk = names(
	"broken-hash", "unverified-hash", "recovery", "moved-target", "wrong-checksum",
	"own-file", "start-order", "volume-version", "larger-window",
)

var namesRefusalError = names(
	"no-such-item", "other-size", "overlapping", "items-dont-fill", "not-packable", "no-room",
	"size-too-large", "places-change", "not-placeable", "has-to-stay", "linked-two-ways",
	"other-boot-block", "other-unpacked-size", "overwrites-itself", "unusable-stream",
	"needs-newer-version",
)

var namesRefusalReason = names(
	"build", "not-parsed", "other-tree", "new-message", "not-linked", "container",
	"pfr-capsule",
)

var namesRemarkLevel = names("info", "error")

var namesStartContent = names(
	"tree", "findings", "changes", "outcome", "run",
)

var namesStartListForm = names("utef", "text")

var namesVariableChange = names(
	"read", "missing", "written", "deleted",
)

var itemTypes = map[string]*itemType{
	"absolute-agent": {name: "absolute-agent"},
	"acpi-table": {name: "acpi-table", subtypes: names(
		"aml", "data", "facs", "unknown",
	)},
	"amd-microcode": {name: "amd-microcode", isMicrocode: true},
	"ami-boot-guard-settings": {name: "ami-boot-guard-settings", subtypes: names(
		"primary", "backup", "unknown",
	)},
	"ami-dmi-entry": {name: "ami-dmi-entry"},
	"ami-dmi-store": {name: "ami-dmi-store", subtypes: names(
		"four-byte-records", "six-byte-records", "seven-byte-records", "nine-byte-records",
		"unknown",
	)},
	"ami-firmware-id":             {name: "ami-firmware-id"},
	"ami-hashed-rom-layout":       {name: "ami-hashed-rom-layout"},
	"ami-hashed-rom-layout-entry": {name: "ami-hashed-rom-layout-entry", subtypes: names("unknown", "volume", "data")},
	"ami-microcode-table":         {name: "ami-microcode-table"},
	"ami-rom-layout":              {name: "ami-rom-layout"},
	"ami-rom-layout-entry":        {name: "ami-rom-layout-entry", subtypes: names("unknown", "volume", "data")},
	"ami-sign-on":                 {name: "ami-sign-on"},
	"apcb-block":                  {name: "apcb-block"},
	"apcb-entry":                  {name: "apcb-entry"},
	"apcb-group":                  {name: "apcb-group"},
	"aptio-capsule-header":        {name: "aptio-capsule-header"},
	"asus-backup-store":           {name: "asus-backup-store"},
	"bios-guard-script":           {name: "bios-guard-script"},
	"bios-id":                     {name: "bios-id"},
	"bios-info-entry": {name: "bios-info-entry", subtypes: names(
		"unknown", "ibb", "post-ibb", "not-in-fit", "microcode", "acm", "manifest", "policy",
		"unused",
	)},
	"bios-info-table":         {name: "bios-info-table"},
	"boot-guard-boot-policy":  {name: "boot-guard-boot-policy"},
	"boot-guard-key-manifest": {name: "boot-guard-key-manifest"},
	"boot-policy-element":     {name: "boot-policy-element"},
	"bpdt-entry":              {name: "bpdt-entry"},
	"bpdt-partition":          {name: "bpdt-partition"},
	"bpdt-store":              {name: "bpdt-store"},
	"capsule": {name: "capsule", subtypes: names(
		"aptio-signed", "aptio-unsigned", "uefi", "toshiba", "unknown",
	)},
	"cbfs-file": {name: "cbfs-file", subtypes: names(
		"deleted", "boot-block", "master-header", "cache", "old-stage", "stage", "payload",
		"fit-payload", "option-rom", "boot-splash", "raw", "vsa", "mbi", "microcode", "intel-fit",
		"fsp", "mrc", "mma", "efi", "structure", "amd-firmware", "cmos-default", "spd",
		"mrc-cache", "cmos-layout", "empty", "unknown",
	)},
	"cbfs-file-system":     {name: "cbfs-file-system"},
	"cbfs-payload-segment": {name: "cbfs-payload-segment", subtypes: names("code", "data", "unknown")},
	"certificate":          {name: "certificate"},
	"chipset-firmware": {name: "chipset-firmware", subtypes: names(
		"smsc", "microchip", "ite", "ene", "nuvoton", "amd", "huawei", "hp", "insyde", "asus",
		"cypress", "infineon", "ti", "parade", "intel", "unknown", "loader", "parts", "part",
		"page",
	)},
	"cmdb-store":                 {name: "cmdb-store"},
	"controller-bios-version":    {name: "controller-bios-version", subtypes: names("microchip", "unknown")},
	"controller-directory":       {name: "controller-directory", subtypes: names("microchip", "unknown")},
	"controller-directory-entry": {name: "controller-directory-entry", subtypes: names("microchip", "unknown")},
	"controller-firmware": {name: "controller-firmware", subtypes: names(
		"smsc", "microchip", "ite", "ene", "nuvoton", "amd", "huawei", "hp", "insyde", "asus",
		"cypress", "infineon", "ti", "parade", "intel", "unknown", "loader", "parts", "part",
		"page",
	)},
	"controller-manifest":     {name: "controller-manifest", subtypes: names("microchip", "unknown")},
	"controller-range-list":   {name: "controller-range-list", subtypes: names("microchip", "unknown")},
	"coreboot-archive":        {name: "coreboot-archive"},
	"coreboot-archive-file":   {name: "coreboot-archive-file"},
	"coreboot-flash-map":      {name: "coreboot-flash-map"},
	"coreboot-flash-map-area": {name: "coreboot-flash-map-area"},
	"cpd-entry":               {name: "cpd-entry"},
	"cpd-extension":           {name: "cpd-extension"},
	"cpd-extension-entry":     {name: "cpd-extension-entry"},
	"cpd-partition": {name: "cpd-partition", subtypes: names(
		"manifest", "metadata", "key", "code", "unknown",
	)},
	"cpd-store":        {name: "cpd-store"},
	"cpd-version":      {name: "cpd-version"},
	"cse-file":         {name: "cse-file"},
	"cse-file-system":  {name: "cse-file-system"},
	"default-settings": {name: "default-settings"},
	"dell-component":   {name: "dell-component"},
	"dell-dvar-entry": {name: "dell-dvar-entry", subtypes: names(
		"invalid", "namespace-guid", "name-id", "name-string", "unknown",
	)},
	"dell-dvar-store":              {name: "dell-dvar-store"},
	"dell-ecc-table":               {name: "dell-ecc-table"},
	"dell-hash-table":              {name: "dell-hash-table"},
	"dell-hash-table-entry":        {name: "dell-hash-table-entry"},
	"dell-record-table":            {name: "dell-record-table"},
	"dell-sist-block":              {name: "dell-sist-block"},
	"dell-volume-hash-table":       {name: "dell-volume-hash-table"},
	"dell-volume-hash-table-entry": {name: "dell-volume-hash-table-entry"},
	"dell-wlan-firmware":           {name: "dell-wlan-firmware"},
	"directory-region": {name: "directory-region", subtypes: names(
		"psp-l1", "psp-l2", "bios-l1", "bios-l2", "unknown",
	)},
	"directory-table": {name: "directory-table", subtypes: names(
		"psp", "combo", "bios", "ish", "firmware-entry", "unknown",
	)},
	"directory-table-entry": {name: "directory-table-entry", subtypes: names(
		"psp", "combo", "bios", "unknown",
	)},
	"dstr-page":   {name: "dstr-page"},
	"elf-headers": {name: "elf-headers"},
	"elf-segment": {name: "elf-segment"},
	"embedded-controller-firmware": {name: "embedded-controller-firmware", subtypes: names(
		"smsc", "microchip", "ite", "ene", "nuvoton", "amd", "huawei", "hp", "insyde", "asus",
		"cypress", "infineon", "ti", "parade", "intel", "unknown", "loader", "parts", "part",
		"page",
	)},
	"evsa-entry": {name: "evsa-entry", subtypes: names(
		"invalid", "unknown", "guid", "name", "data",
	)},
	"evsa-store":       {name: "evsa-store"},
	"executable-image": {name: "executable-image", subtypes: names("pe32", "te", "unknown")},
	"fasr-manifest":    {name: "fasr-manifest"},
	"fdc-store":        {name: "fdc-store"},
	"file": {name: "file", isFile: true, subtypes: names(
		"raw", "freeform", "sec-core", "pei-core", "dxe-core", "pei-module", "dxe-driver",
		"combined-pei-dxe", "application", "smm-module", "volume-image", "combined-smm-dxe",
		"smm-core", "mm-standalone-module", "mm-standalone-core", "phoenix-flash-code", "pad",
		"unknown",
	)},
	"flash-descriptor": {name: "flash-descriptor", subtypes: names(
		"main", "backup", "spare", "unknown",
	)},
	"fmp-payload": {name: "fmp-payload"},
	"fpt-entry":   {name: "fpt-entry", subtypes: names("valid", "invalid", "unknown")},
	"fpt-partition": {name: "fpt-partition", subtypes: names(
		"code", "data", "glut", "nvram", "generic", "effs", "unknown", "zero", "one",
	)},
	"fpt-store": {name: "fpt-store", subtypes: names(
		"primary", "backup", "unknown",
	)},
	"free-space": {name: "free-space"},
	"fsp-info-header": {name: "fsp-info-header", subtypes: names(
		"unknown", "whole", "fsp-t", "fsp-m", "fsp-s", "fsp-o",
	)},
	"fsp-manifest": {name: "fsp-manifest"},
	"fsp-settings": {name: "fsp-settings", subtypes: names(
		"fsp-t", "fsp-m", "fsp-s", "unknown",
	)},
	"ftw-store":               {name: "ftw-store"},
	"fujitsu-flash-map":       {name: "fujitsu-flash-map"},
	"fujitsu-flash-map-entry": {name: "fujitsu-flash-map-entry"},
	"fujitsu-packed-data":     {name: "fujitsu-packed-data"},
	"gpnv-block":              {name: "gpnv-block"},
	"gpnv-store":              {name: "gpnv-store"},
	"hp-boot-block": {name: "hp-boot-block", subtypes: names(
		"backup", "signature", "unknown",
	)},
	"hp-boot-copy-mark":       {name: "hp-boot-copy-mark"},
	"hp-copy-table":           {name: "hp-copy-table"},
	"hp-flash-log":            {name: "hp-flash-log"},
	"hp-hash-table":           {name: "hp-hash-table"},
	"hp-hash-table-entry":     {name: "hp-hash-table-entry"},
	"hp-hash-table-signature": {name: "hp-hash-table-signature"},
	"hp-range-table":          {name: "hp-range-table"},
	"hp-range-table-entry":    {name: "hp-range-table-entry"},
	"hp-rom-layout":           {name: "hp-rom-layout"},
	"hp-rom-layout-entry":     {name: "hp-rom-layout-entry"},
	"hp-signature-page":       {name: "hp-signature-page"},
	"hp-version-block":        {name: "hp-version-block"},
	"hp-volume-block":         {name: "hp-volume-block"},
	"hp-volume-signature":     {name: "hp-volume-signature"},
	"ifwi-header": {name: "ifwi-header", subtypes: names(
		"primary", "backup", "unknown",
	)},
	"ifwi-partition": {name: "ifwi-partition", subtypes: names("boot", "data", "unknown")},
	"image": {name: "image", subtypes: names(
		"intel", "uefi", "amd", "me-update", "unknown",
	)},
	"image-descriptor":              {name: "image-descriptor"},
	"imd-directory":                 {name: "imd-directory"},
	"imd-record":                    {name: "imd-record"},
	"insyde-dmi-entry":              {name: "insyde-dmi-entry"},
	"insyde-dmi-store":              {name: "insyde-dmi-store"},
	"insyde-flash-device-map-entry": {name: "insyde-flash-device-map-entry"},
	"insyde-flash-device-map-store": {name: "insyde-flash-device-map-store"},
	"insyde-software-list":          {name: "insyde-software-list"},
	"insyde-stored-file":            {name: "insyde-stored-file"},
	"insyde-version-table":          {name: "insyde-version-table"},
	"intel-acm": {name: "intel-acm", subtypes: names(
		"txt", "startup", "boot-guard", "unknown",
	)},
	"intel-fit":       {name: "intel-fit"},
	"intel-fit-entry": {name: "intel-fit-entry"},
	"intel-microcode": {name: "intel-microcode", isMicrocode: true},
	"keyboard-controller-firmware": {name: "keyboard-controller-firmware", subtypes: names(
		"smsc", "microchip", "ite", "ene", "nuvoton", "amd", "huawei", "hp", "insyde", "asus",
		"cypress", "infineon", "ti", "parade", "intel", "unknown", "loader", "parts", "part",
		"page",
	)},
	"lenovo-area":             {name: "lenovo-area"},
	"lenovo-area-table":       {name: "lenovo-area-table"},
	"lenovo-area-table-entry": {name: "lenovo-area-table-entry"},
	"lenovo-flash-map":        {name: "lenovo-flash-map"},
	"lenovo-flash-map-entry":  {name: "lenovo-flash-map-entry"},
	"lenovo-tcpa-block":       {name: "lenovo-tcpa-block"},
	"lenovo-tcpa-record":      {name: "lenovo-tcpa-record"},
	"lenovo-tpm-firmware":     {name: "lenovo-tpm-firmware"},
	"lenovo-vpd":              {name: "lenovo-vpd"},
	"lenv-entry":              {name: "lenv-entry"},
	"lenv-store":              {name: "lenv-store"},
	"me-manifest-entry": {name: "me-manifest-entry", subtypes: names(
		"module", "extension", "unknown",
	)},
	"me-module": {name: "me-module", subtypes: names(
		"manifest", "chunk-table", "huffman-data", "code", "unknown",
	)},
	"me-partition": {name: "me-partition", subtypes: names(
		"code", "data", "glut", "nvram", "generic", "effs", "unknown", "zero", "one",
	)},
	"nsdb-entry": {name: "nsdb-entry"},
	"nsdb-store": {name: "nsdb-store"},
	"nvar-entry": {name: "nvar-entry", subtypes: names(
		"invalid", "invalid-link", "link", "data", "full", "unknown",
	)},
	"nvar-guid-store": {name: "nvar-guid-store"},
	"option-rom":      {name: "option-rom"},
	"padding": {name: "padding", subtypes: names(
		"zero", "one", "data", "unknown",
	)},
	"pcd-database": {name: "pcd-database"},
	"pfr-block": {name: "pfr-block", subtypes: names(
		"unknown", "platform-manifest", "volume-manifest", "update-capsule",
		"attestation-manifest", "controller-capsule", "bmc-manifest", "bmc-capsule",
	)},
	"pfr-block-entry": {name: "pfr-block-entry", subtypes: names(
		"definition", "measurement", "update-pages", "unknown",
	)},
	"phoenix-block-directory":       {name: "phoenix-block-directory"},
	"phoenix-cmos-map":              {name: "phoenix-cmos-map"},
	"phoenix-cmos-variable":         {name: "phoenix-cmos-variable"},
	"phoenix-flash-directory":       {name: "phoenix-flash-directory"},
	"phoenix-flash-directory-entry": {name: "phoenix-flash-directory-entry"},
	"phoenix-flash-map-entry":       {name: "phoenix-flash-map-entry", subtypes: names("volume", "data", "unknown")},
	"phoenix-flash-map-store":       {name: "phoenix-flash-map-store"},
	"phoenix-variable-entry":        {name: "phoenix-variable-entry"},
	"phoenix-variable-store":        {name: "phoenix-variable-store"},
	"picture": {name: "picture", subtypes: names(
		"webp", "gif", "pcx", "tga", "jpeg", "bmp", "png", "unknown",
	)},
	"picture-list":         {name: "picture-list"},
	"platform-boot-policy": {name: "platform-boot-policy"},
	"power-unit-firmware": {name: "power-unit-firmware", subtypes: names(
		"smsc", "microchip", "ite", "ene", "nuvoton", "amd", "huawei", "hp", "insyde", "asus",
		"cypress", "infineon", "ti", "parade", "intel", "unknown", "loader", "parts", "part",
		"page",
	)},
	"ppam-manifest": {name: "ppam-manifest", subtypes: names(
		"signed", "unsigned", "unknown",
	)},
	"ppam-module": {name: "ppam-module"},
	"psp-file": {name: "psp-file", subtypes: names(
		"psp", "bios", "any", "unlisted", "unknown",
	)},
	"public-key":            {name: "public-key"},
	"qualcomm-hash-segment": {name: "qualcomm-hash-segment"},
	"qualcomm-image":        {name: "qualcomm-image"},
	"region": {name: "region", subtypes: names(
		"descriptor", "bios", "me", "gbe", "pdr", "dev-exp1", "bios2", "microcode", "ec",
		"dev-exp2", "ie", "tgbe1", "tgbe2", "reserved1", "reserved2", "ptt", "osse", "padding",
		"ese", "imd", "psp-l1", "psp-l2", "bios-l1", "bios-l2", "unknown",
	)},
	"section": {name: "section", isSection: true, subtypes: names(
		"compressed", "guid-defined", "disposable", "pe32", "pic", "te", "dxe-depex", "version",
		"ui", "16-bit", "volume-image", "freeform-guid", "raw", "pei-depex", "mm-depex",
		"insyde-postcode", "phoenix-postcode", "phoenix-pe32", "phoenix-code-reference",
		"unknown",
	)},
	"secure-boot-keys":      {name: "secure-boot-keys"},
	"signature-list":        {name: "signature-list"},
	"slic-data":             {name: "slic-data", subtypes: names("pubkey", "marker", "unknown")},
	"smbios-structure":      {name: "smbios-structure"},
	"smbios-table":          {name: "smbios-table"},
	"sony-picture":          {name: "sony-picture"},
	"sound":                 {name: "sound"},
	"startup-ap-data-entry": {name: "startup-ap-data-entry", subtypes: names("x86-128k", "unknown")},
	"super-io-firmware": {name: "super-io-firmware", subtypes: names(
		"smsc", "microchip", "ite", "ene", "nuvoton", "amd", "huawei", "hp", "insyde", "asus",
		"cypress", "infineon", "ti", "parade", "intel", "unknown", "loader", "parts", "part",
		"page",
	)},
	"surface-region-list":       {name: "surface-region-list"},
	"surface-region-list-entry": {name: "surface-region-list-entry"},
	"sysf-entry": {name: "sysf-entry", subtypes: names(
		"invalid", "normal", "unknown",
	)},
	"sysf-store": {name: "sysf-store"},
	"thunderbolt-firmware": {name: "thunderbolt-firmware", subtypes: names(
		"smsc", "microchip", "ite", "ene", "nuvoton", "amd", "huawei", "hp", "insyde", "asus",
		"cypress", "infineon", "ti", "parade", "intel", "unknown", "loader", "parts", "part",
		"page",
	)},
	"usb-controller-firmware": {name: "usb-controller-firmware", subtypes: names(
		"smsc", "microchip", "ite", "ene", "nuvoton", "amd", "huawei", "hp", "insyde", "asus",
		"cypress", "infineon", "ti", "parade", "intel", "unknown", "loader", "parts", "part",
		"page",
	)},
	"usbc-controller-firmware": {name: "usbc-controller-firmware", subtypes: names(
		"smsc", "microchip", "ite", "ene", "nuvoton", "amd", "huawei", "hp", "insyde", "asus",
		"cypress", "infineon", "ti", "parade", "intel", "unknown", "loader", "parts", "part",
		"page",
	)},
	"var2-entry": {name: "var2-entry", subtypes: names(
		"group", "variable", "unknown",
	)},
	"var2-store":       {name: "var2-store"},
	"vboot-block":      {name: "vboot-block"},
	"vboot-gbb":        {name: "vboot-gbb"},
	"video-bios-table": {name: "video-bios-table"},
	"volume": {name: "volume", isVolume: true, subtypes: names(
		"unknown", "ffs2", "ffs3", "nvram", "apple-microcode", "phoenix",
	)},
	"volume-template": {name: "volume-template"},
	"vss-entry": {name: "vss-entry", subtypes: names(
		"invalid", "standard", "apple", "auth", "intel", "unknown",
	)},
	"vss-store":  {name: "vss-store"},
	"vss2-store": {name: "vss2-store"},
}
