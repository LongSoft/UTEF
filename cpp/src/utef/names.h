// SPDX-License-Identifier: BSD-2-Clause
// scripts/make_names.py makes this file from schema/utef.schema.json. Change that one, and not this.

#ifndef UTEF_NAMES_H
#define UTEF_NAMES_H

#include "view.h"

#include <cstddef>
#include <cstdint>

namespace utef {

// All lists. The values of an enum below are the places in the list of the same name
enum class List {
    AccessHow, Amount, BuildError, By, Content, Do, Ending, Exit, How, InterfaceChange, Key, Kind, Level, ListForm,
    LogResult, None, Packing, Part, Position, Reason, RemarkLevel, Risk, Role, SubtypeOfAcpiTable,
    SubtypeOfAmiBootGuardSettings, SubtypeOfAmiDmiStore, SubtypeOfAmiHashedRomLayoutEntry, SubtypeOfBiosInfoEntry,
    SubtypeOfCapsule, SubtypeOfCbfsFile, SubtypeOfCbfsPayloadSegment, SubtypeOfChipsetFirmware,
    SubtypeOfControllerBiosVersion, SubtypeOfCpdPartition, SubtypeOfDellDvarEntry, SubtypeOfDirectoryRegion,
    SubtypeOfDirectoryTable, SubtypeOfDirectoryTableEntry, SubtypeOfEvsaEntry, SubtypeOfExecutableImage, SubtypeOfFile,
    SubtypeOfFlashDescriptor, SubtypeOfFptEntry, SubtypeOfFptPartition, SubtypeOfFspInfoHeader, SubtypeOfFspSettings,
    SubtypeOfHpBootBlock, SubtypeOfIfwiPartition, SubtypeOfImage, SubtypeOfIntelAcm, SubtypeOfMeManifestEntry,
    SubtypeOfMeModule, SubtypeOfNvarEntry, SubtypeOfPadding, SubtypeOfPfrBlock, SubtypeOfPfrBlockEntry,
    SubtypeOfPicture, SubtypeOfPpamManifest, SubtypeOfPspFile, SubtypeOfRegion, SubtypeOfSection, SubtypeOfSlicData,
    SubtypeOfStartupApDataEntry, SubtypeOfSysfEntry, SubtypeOfVar2Entry, SubtypeOfVolume, SubtypeOfVssEntry, Type,
    VariableChange, Verdict, What, Where
};

typedef View<View<char>> NameList;

// The names of a list, sorted by their bytes. List::None has none
NameList names_of(List list) noexcept;

// What a type is to a change, which finds only the last four by a GUID, a number or a microcode
enum class ItemKind : unsigned char {
    Other, File, Section, Volume, Microcode
};

struct TypeFacts {
    // Whether version 1 was published with this type. The next four never change, and count only for
    // such types: an item of any other one can have each of these fields or not, also if it is known
    bool is_first;
    bool has_subtype;   // Always. Any other type can have one too, as its first subtype can come later
    bool has_number;
    bool has_guid;      // Or can have one
    bool has_microcode;
    // These two grow with the schema
    ItemKind kind;
    List subtypes;      // Or List::None
};

// The value of any enum below for a name that is not in its list
const std::uint16_t NOT_IN_LIST = 0xffff;

enum class AccessHow : std::uint16_t {
    Read, Run, Write
};

enum class Amount : std::uint16_t {
    Full, Partial
};

enum class BuildError : std::uint16_t {
    HasToStay, ItemsDontFill, LinkedTwoWays, NeedsNewerVersion, NoRoom, NoSuchItem, NotPackable, NotPlaceable,
    OtherBootBlock, OtherSize, OtherUnpackedSize, Overlapping, OverwritesItself, PlacesChange, SizeTooLarge,
    UnusableStream
};

enum class By : std::uint16_t {
    Hash, Signature
};

enum class Content : std::uint16_t {
    Changes, Findings, Outcome, Run, Tree
};

enum class Do : std::uint16_t {
    Insert, Keep, Patch, Remove, Replace
};

enum class Ending : std::uint16_t {
    Exit, Fault, Limit, Loop, Reset, Returned, Waits
};

enum class Exit : std::uint16_t {
    Done, EndedOtherwise, NoMemory, NothingToChange, OpenQuestions, Refused, WrongArguments, WrongFile, WrongList
};

enum class How : std::uint16_t {
    Any, Gpi, Guid, IoTrap, PowerButton, Sleep, Software, StandbyButton, Timer, Usb
};

enum class InterfaceChange : std::uint16_t {
    Called, Found, Installed, Missing, Removed, StandIn, Unmet, WaitedFor
};

enum class Key : std::uint16_t {
    Address, Alignment, Allowed, Amount, At, Body, BootMode, Buffer, By, Bytes, Causes, Change, Code, CodeType, Content,
    Continues, Coverage, Data, Do, Ending, Error, Exit, ExitCode, File, Find, Form, Format, From, Function, Guid,
    Header, How, Id, IgnoredWrites, Image, ImageRanges, InTheWay, Info, Inner, Item, Items, Kind, Level, Line, List,
    Microcode, Missing, Module, Name, NewImage, Number, Offset, PackedSize, Packing, Part, Patches, Path, Place, Plan,
    Port, Position, Program, ProgramVersion, Provider, Reason, Region, Result, Risk, Role, Sha256, Size, Status,
    StatusName, Subtype, Tail, Text, Times, Tried, Type, Value, Version, Volume, WantedFor, WaysOut, What, Where, Which,
    Write, Written
};

enum class Kind : std::uint16_t {
    Access, Call, Change, Code, End, Handler, Hob, Interface, Item, Log, MadeUp, Message, Module, Note, Problem,
    Question, Refusal, Remark, Resolved, Service, Start, State, Variable
};

enum class Level : std::uint16_t {
    Error, Info, Warning
};

enum class ListForm : std::uint16_t {
    Text, Utef
};

enum class LogResult : std::uint16_t {
    Changed, Copied, Failed, Grown, Inserted, Kept, Linked, Moved, NewVersion, NotLinked, NotPacked, OtherHeader,
    Packed, Passed, Removed, Renewed, Reordered, Replaced, RightNow, Shrunk, Stays, Tried, Unaligned, Unchanged, Widened
};

enum class Packing : std::uint16_t {
    Brotli, Chunks, Efi11, Gzip, Huffman, Lz4, Lzma, LzmaIntelLegacy, LzmaSplitCode, LzmaX86, Tiano, Unknown, Xor, Xz,
    Zlib, Zstd
};

enum class Part : std::uint16_t {
    Body
};

enum class Position : std::uint16_t {
    After, Before, Into
};

enum class Reason : std::uint16_t {
    Build, Container, NewMessage, NotLinked, NotParsed, OtherTree, PfrCapsule
};

enum class RemarkLevel : std::uint16_t {
    Error, Info
};

enum class Risk : std::uint16_t {
    BrokenHash, LargerWindow, MovedTarget, OwnFile, Recovery, StartOrder, UnverifiedHash, VolumeVersion, WrongChecksum
};

enum class Role : std::uint16_t {
    Main, Needed
};

enum class Type : std::uint16_t {
    AbsoluteAgent, AcpiTable, AmdMicrocode, AmiBootGuardSettings, AmiDmiEntry, AmiDmiStore, AmiFirmwareId,
    AmiHashedRomLayout, AmiHashedRomLayoutEntry, AmiMicrocodeTable, AmiRomLayout, AmiRomLayoutEntry, AmiSignOn,
    ApcbBlock, ApcbEntry, ApcbGroup, AptioCapsuleHeader, AsusBackupStore, BiosGuardScript, BiosId, BiosInfoEntry,
    BiosInfoTable, BootGuardBootPolicy, BootGuardKeyManifest, BootPolicyElement, BpdtEntry, BpdtPartition, BpdtStore,
    Capsule, CbfsFile, CbfsFileSystem, CbfsPayloadSegment, Certificate, ChipsetFirmware, CmdbStore,
    ControllerBiosVersion, ControllerDirectory, ControllerDirectoryEntry, ControllerFirmware, ControllerManifest,
    ControllerRangeList, CorebootArchive, CorebootArchiveFile, CorebootFlashMap, CorebootFlashMapArea, CpdEntry,
    CpdExtension, CpdExtensionEntry, CpdPartition, CpdStore, CpdVersion, CseFile, CseFileSystem, DefaultSettings,
    DellComponent, DellDvarEntry, DellDvarStore, DellEccTable, DellHashTable, DellHashTableEntry, DellRecordTable,
    DellSistBlock, DellVolumeHashTable, DellVolumeHashTableEntry, DellWlanFirmware, DirectoryRegion, DirectoryTable,
    DirectoryTableEntry, DstrPage, ElfHeaders, ElfSegment, EmbeddedControllerFirmware, EvsaEntry, EvsaStore,
    ExecutableImage, FasrManifest, FdcStore, File, FlashDescriptor, FmpPayload, FptEntry, FptPartition, FptStore,
    FreeSpace, FspInfoHeader, FspManifest, FspSettings, FtwStore, FujitsuFlashMap, FujitsuFlashMapEntry,
    FujitsuPackedData, GpnvBlock, GpnvStore, HpBootBlock, HpBootCopyMark, HpCopyTable, HpFlashLog, HpHashTable,
    HpHashTableEntry, HpHashTableSignature, HpRangeTable, HpRangeTableEntry, HpRomLayout, HpRomLayoutEntry,
    HpSignaturePage, HpVersionBlock, HpVolumeBlock, HpVolumeSignature, IfwiHeader, IfwiPartition, Image,
    ImageDescriptor, ImdDirectory, ImdRecord, InsydeDmiEntry, InsydeDmiStore, InsydeFlashDeviceMapEntry,
    InsydeFlashDeviceMapStore, InsydeSoftwareList, InsydeStoredFile, InsydeVersionTable, IntelAcm, IntelFit,
    IntelFitEntry, IntelMicrocode, KeyboardControllerFirmware, LenovoArea, LenovoAreaTable, LenovoAreaTableEntry,
    LenovoFlashMap, LenovoFlashMapEntry, LenovoTcpaBlock, LenovoTcpaRecord, LenovoTpmFirmware, LenovoVpd, LenvEntry,
    LenvStore, MeManifestEntry, MeModule, MePartition, NsdbEntry, NsdbStore, NvarEntry, NvarGuidStore, OptionRom,
    Padding, PcdDatabase, PfrBlock, PfrBlockEntry, PhoenixBlockDirectory, PhoenixCmosMap, PhoenixCmosVariable,
    PhoenixFlashDirectory, PhoenixFlashDirectoryEntry, PhoenixFlashMapEntry, PhoenixFlashMapStore, PhoenixVariableEntry,
    PhoenixVariableStore, Picture, PictureList, PlatformBootPolicy, PowerUnitFirmware, PpamManifest, PpamModule,
    PspFile, PublicKey, QualcommHashSegment, QualcommImage, Region, Section, SecureBootKeys, SignatureList, SlicData,
    SmbiosStructure, SmbiosTable, SonyPicture, Sound, StartupApDataEntry, SuperIoFirmware, SurfaceRegionList,
    SurfaceRegionListEntry, SysfEntry, SysfStore, ThunderboltFirmware, UsbControllerFirmware, UsbcControllerFirmware,
    Var2Entry, Var2Store, VbootBlock, VbootGbb, VideoBiosTable, Volume, VolumeTemplate, VssEntry, VssStore, Vss2Store
};

enum class VariableChange : std::uint16_t {
    Deleted, Missing, Read, Written
};

enum class Verdict : std::uint16_t {
    Invalid, NotVerified, Valid
};

enum class What : std::uint16_t {
    Entry, Handler, Notification
};

enum class Where : std::uint16_t {
    Buffer, Outside
};

const std::size_t KEY_COUNT = 89;

const Type UNKNOWN_TYPE = static_cast<Type>(NOT_IN_LIST);

// UNKNOWN_TYPE is no first type, and of ItemKind::Other
TypeFacts facts_of(Type type) noexcept;

}  // namespace utef

#endif
