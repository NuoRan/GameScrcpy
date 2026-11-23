#include "gs/ext/Diagnostics.h"

#include <algorithm>

namespace gs::ext {

std::string_view codeName(Code code) noexcept
{
    switch (code) {
    case Code::TooLarge:
        return "too-large";
    case Code::MalformedJson:
        return "malformed-json";
    case Code::NotAnObject:
        return "not-an-object";
    case Code::MissingField:
        return "missing-field";
    case Code::WrongType:
        return "wrong-type";
    case Code::UnknownField:
        return "unknown-field";
    case Code::TooLong:
        return "too-long";
    case Code::TooMany:
        return "too-many";
    case Code::OutOfRange:
        return "out-of-range";
    case Code::Duplicate:
        return "duplicate";
    case Code::SchemaVersion:
        return "schema-version";
    case Code::IdInvalid:
        return "id-invalid";
    case Code::IdReserved:
        return "id-reserved";
    case Code::VersionInvalid:
        return "version-invalid";
    case Code::RangeInvalid:
        return "range-invalid";
    case Code::UrlInvalid:
        return "url-invalid";
    case Code::PathInvalid:
        return "path-invalid";
    case Code::ExtensionPointUnknown:
        return "extension-point-unknown";
    case Code::ContributionUndeclared:
        return "contribution-undeclared";
    case Code::FilterFileInvalid:
        return "filter-file-invalid";
    case Code::FilterDirectiveInvalid:
        return "filter-directive-invalid";
    case Code::FilterPassMissing:
        return "filter-pass-missing";
    case Code::FilterNameReserved:
        return "filter-name-reserved";
    case Code::ThemeTokenInvalid:
        return "theme-token-invalid";
    case Code::ThemeColorInvalid:
        return "theme-color-invalid";
    case Code::SettingKeyInvalid:
        return "setting-key-invalid";
    case Code::SettingChoicesMissing:
        return "setting-choices-missing";
    case Code::SettingRangeInvalid:
        return "setting-range-invalid";
    case Code::SettingDefaultInvalid:
        return "setting-default-invalid";
    case Code::SettingFieldUnused:
        return "setting-field-unused";
    case Code::PermissionUnknown:
        return "permission-unknown";
    case Code::PermissionNeverGranted:
        return "permission-never-granted";
    case Code::PermissionReasonMissing:
        return "permission-reason-missing";
    case Code::PermissionNotAllowed:
        return "permission-not-allowed";
    case Code::PermissionHostsMissing:
        return "permission-hosts-missing";
    case Code::PermissionHostInvalid:
        return "permission-host-invalid";
    case Code::PermissionAnyHost:
        return "permission-any-host";
    case Code::PermissionPathsMissing:
        return "permission-paths-missing";
    case Code::PermissionFieldUnused:
        return "permission-field-unused";
    case Code::DependencyMissing:
        return "dependency-missing";
    case Code::DependencyVersion:
        return "dependency-version";
    case Code::DependencyConflict:
        return "dependency-conflict";
    case Code::DependencyCycle:
        return "dependency-cycle";
    case Code::DependencyUnstable:
        return "dependency-unstable";
    case Code::DependencyOptionalMissing:
        return "dependency-optional-missing";
    case Code::HostApiMissing:
        return "host-api-missing";
    case Code::HostApiVersion:
        return "host-api-version";
    case Code::HostApiOutdated:
        return "host-api-outdated";
    case Code::ArchiveUnreadable:
        return "archive-unreadable";
    case Code::ArchiveTooManyEntries:
        return "archive-too-many-entries";
    case Code::ArchiveEntryTooLarge:
        return "archive-entry-too-large";
    case Code::ArchiveTooLarge:
        return "archive-too-large";
    case Code::ArchiveUnsafePath:
        return "archive-unsafe-path";
    case Code::ArchiveLink:
        return "archive-link";
    case Code::ArchiveEncrypted:
        return "archive-encrypted";
    case Code::ArchiveNameClash:
        return "archive-name-clash";
    case Code::ArchiveCorrupt:
        return "archive-corrupt";
    case Code::ArchiveWriteFailed:
        return "archive-write-failed";
    case Code::ManifestMissing:
        return "manifest-missing";
    case Code::FileMissing:
        return "file-missing";
    case Code::FilterSettingMismatch:
        return "filter-setting-mismatch";
    case Code::InstallMismatch:
        return "install-mismatch";
    case Code::TextureUnreadable:
        return "texture-unreadable";
    case Code::FilterCompileFailed:
        return "filter-compile-failed";
    case Code::ConsentRequired:
        return "consent-required";
    case Code::BundleIndexMissing:
        return "bundle-index-missing";
    case Code::BundlePackageMissing:
        return "bundle-package-missing";
    case Code::BundlePackageMismatch:
        return "bundle-package-mismatch";
    case Code::BundleBuiltinMissing:
        return "bundle-builtin-missing";
    case Code::ProfileNameInvalid:
        return "profile-name-invalid";
    case Code::ProfileTargetInvalid:
        return "profile-target-invalid";
    case Code::ProfileInvalid:
        return "profile-invalid";
    case Code::PatchInvalid:
        return "patch-invalid";
    case Code::PatchTargetMissing:
        return "patch-target-missing";
    case Code::NativeDllInvalid:
        return "native-dll-invalid";
    case Code::NativeNameInvalid:
        return "native-name-invalid";
    case Code::NativeTypeInvalid:
        return "native-type-invalid";
    case Code::NativePermissionUndeclared:
        return "native-permission-undeclared";
    case Code::NativeLoadFailed:
        return "native-load-failed";
    case Code::NativeMismatch:
        return "native-mismatch";
    case Code::NativeCrashed:
        return "native-crashed";
    case Code::AuthorKeyInvalid:
        return "author-key-invalid";
    case Code::NativeRefused:
        return "native-refused";
    case Code::ScriptNameInvalid:
        return "script-name-invalid";
    case Code::ScriptEntryInvalid:
        return "script-entry-invalid";
    case Code::PanelNameInvalid:
        return "panel-name-invalid";
    case Code::NativeParamInvalid:
        return "native-param-invalid";
    case Code::NativeParamUnused:
        return "native-param-unused";
    case Code::NativeTargetUnknown:
        return "native-target-unknown";
    case Code::NativeModuleFailed:
        return "native-module-failed";
    case Code::TourTargetInvalid:
        return "tour-target-invalid";
    case Code::SpeechEngineInvalid:
        return "speech-engine-invalid";
    case Code::InputNameInvalid:
        return "input-name-invalid";
    case Code::ServiceSchemaInvalid:
        return "service-schema-invalid";
    case Code::ServiceTargetInvalid:
        return "service-target-invalid";
    case Code::NativeArchitectureUnknown:
        return "native-architecture-unknown";
    case Code::NativeArchitectureMissing:
        return "native-architecture-missing";
    case Code::NativeMachineMismatch:
        return "native-machine-mismatch";
    case Code::NativeEntryMissing:
        return "native-entry-missing";
    case Code::SignatureInvalid:
        return "signature-invalid";
    case Code::SignatureMissing:
        return "signature-missing";
    case Code::PublisherChanged:
        return "publisher-changed";
    case Code::SigningKeyMismatch:
        return "signing-key-mismatch";
    case Code::CliCommandInvalid:
        return "cli-command-invalid";
    case Code::ConverterInvalid:
        return "converter-invalid";
    case Code::AiProviderInvalid:
        return "ai-provider-invalid";
    case Code::VisionEngineInvalid:
        return "vision-engine-invalid";
    case Code::LocaleInvalid:
        return "locale-invalid";
    case Code::PermissionPathsFixed:
        return "permission-paths-fixed";
    case Code::GameScrcpyVersionMissing:
        return "gamescrcpy-missing";
    case Code::PublisherNotRemembered:
        return "publisher-not-remembered";
    case Code::InstallRollbackFailed:
        return "install-rollback-failed";
    case Code::FolderUnreadable:
        return "folder-unreadable";
    case Code::Cancelled:
        return "cancelled";
    }
    return "unknown";
}

std::string_view fixHint(Code code) noexcept
{
    switch (code) {
    case Code::TooLarge:
        return "Keep manifest.json under 256 KiB and nest objects at most 32 levels deep.";
    case Code::MalformedJson:
        return "Make manifest.json valid JSON (UTF-8, double-quoted keys, no trailing commas or comments).";
    case Code::NotAnObject:
        return "Make the top level of manifest.json, and every place the schema expects one, a JSON object.";
    case Code::MissingField:
        return "Add the required field named in the path.";
    case Code::WrongType:
        return "Give the field the JSON type the schema expects.";
    case Code::UnknownField:
        return "Remove the field or fix its spelling; it is ignored.";
    case Code::TooLong:
        return "Shorten the text to the maximum length the schema gives.";
    case Code::TooMany:
        return "Keep the list within the maximum number of items the schema gives.";
    case Code::OutOfRange:
        return "Use a value within the range the schema gives.";
    case Code::Duplicate:
        return "Give each entry a name or key used only once.";
    case Code::SchemaVersion:
        return "Set \"schemaVersion\" to 1; a newer schema needs a newer GameScrcpy.";
    case Code::IdInvalid:
        return "Write the id as \"author.name\": lowercase letters, digits and hyphens in at least two dot-separated "
               "parts, 64 characters at most, such as \"alice.crt-filter\".";
    case Code::IdReserved:
        return "Ids starting with \"gamescrcpy.\" are reserved for official extensions; use your own author name.";
    case Code::VersionInvalid:
        return "Write a semantic version MAJOR.MINOR.PATCH, optionally with a pre-release tag, such as \"1.2.0\" or "
               "\"2.0.0-beta.1\".";
    case Code::RangeInvalid:
        return "Write a version range such as \"^1.2\", \"~1.2.3\", \"1.2.3\", \">=1.0 <3\" or \"*\".";
    case Code::UrlInvalid:
        return "Use an https:// address.";
    case Code::PathInvalid:
        return "Use a relative path inside the package with forward slashes, without \"..\" or a drive letter.";
    case Code::ExtensionPointUnknown:
        return "Use one of the extension points: profile, theme, filter, script, command, preset, native, component, "
               "task.";
    case Code::ContributionUndeclared:
        return "Declare the extension point of this contribution in \"requires\" with the interface version you build "
               "against.";
    case Code::FilterFileInvalid:
        return "Point \"file\" at an .hlsl shader inside the package.";
    case Code::FilterDirectiveInvalid:
        return "Write directives as \"//! PARAM <name> <float|int|bool> <default> [<min> <max> [<step>]]\", "
               "\"//! PASS <name> [scale=<ratio>] [format=rgba8|rgba16f]\" or \"//! TEXTURE <name> <file.png>\".";
    case Code::FilterPassMissing:
        return "Declare each pass with \"//! PASS <name>\" and define float4 <name>(float2 uv) for it.";
    case Code::FilterNameReserved:
        return "Choose another name: Original, Source, Linear, Point, SourceSize, OriginalSize, OutputSize, Frame "
               "and names starting with \"Gs\" belong to the host.";
    case Code::ThemeTokenInvalid:
        return "Use one of GameScrcpy's color token names, written in lowerCamelCase, such as \"bgBase\" or "
               "\"textPrimary\"; other names are ignored.";
    case Code::ThemeColorInvalid:
        return "Write colors as #RRGGBB or #AARRGGBB.";
    case Code::SettingKeyInvalid:
        return "Start the key with a letter and use letters and digits only, 64 characters at most.";
    case Code::SettingChoicesMissing:
        return "List the choices of a \"choice\" setting in \"choices\".";
    case Code::SettingRangeInvalid:
        return "Keep \"min\" at or below \"max\" and make \"step\" positive.";
    case Code::SettingDefaultInvalid:
        return "Give \"default\" a value of the setting's type, within its range, choices and maximum length.";
    case Code::SettingFieldUnused:
        return "Remove the field: it does not apply to this setting type.";
    case Code::PermissionUnknown:
        return "Use a permission from the list: device.input, device.screen, device.clipboard, device.apps, "
               "devices.other, mapping, notify, network, files.pick, files.paths, input.read, hardware, ai.";
    case Code::PermissionNeverGranted:
        return "adb.shell is never granted to extensions; use the device.* permissions for what you need.";
    case Code::PermissionReasonMissing:
        return "Say in \"reason\", in one sentence of at most 120 characters, why the extension needs the permission.";
    case Code::PermissionNotAllowed:
        return "Only code can ask for permissions: declare \"script\", \"component\", \"task\" or \"native\" in "
               "\"requires\", or remove the permissions.";
    case Code::PermissionHostsMissing:
        return "List the hosts the extension talks to in \"hosts\", such as \"api.example.com\" or \"*.example.com\".";
    case Code::PermissionHostInvalid:
        return "Write each host as a domain name, optionally starting with \"*.\" and ending with \":port\".";
    case Code::PermissionAnyHost:
        return "\"*\" lets the extension talk to any host; list the hosts it needs instead if you can.";
    case Code::PermissionPathsMissing:
        return "Name the folders the extension reads or writes in \"folders\", such as [{ \"name\": \"exports\", "
               "\"purpose\": \"Where it saves your recordings.\" }]; the user picks each real folder the first time.";
    case Code::PermissionFieldUnused:
        return "Remove the field: it does not apply to this permission.";
    case Code::DependencyMissing:
        return "Install the extension this one depends on, or remove the dependency.";
    case Code::DependencyVersion:
        return "Install a version of the dependency that the version range accepts, or widen the range.";
    case Code::DependencyConflict:
        return "Extensions need versions of the same dependency that no single installed version satisfies; update "
               "one of them.";
    case Code::DependencyCycle:
        return "Break the dependency cycle: extensions cannot depend on each other in a loop.";
    case Code::DependencyUnstable:
        return "Two extensions ask for versions of each other that keep changing which one is picked; install one "
               "version of each, or remove one of them.";
    case Code::DependencyOptionalMissing:
        return "The optional dependency is not available; the extension works without it.";
    case Code::HostApiMissing:
        return "This GameScrcpy does not offer the extension point; update GameScrcpy.";
    case Code::HostApiVersion:
        return "This GameScrcpy offers other interface versions of the extension point; update GameScrcpy or build "
               "against a version it offers.";
    case Code::HostApiOutdated:
        return "This extension was made for an older GameScrcpy, which offered only versions below its version range. "
               "Write the version this GameScrcpy offers, such as \"native\": \"^2.0\", in \"requires\"; ask the "
               "author for a new version or check for updates.";
    case Code::ArchiveUnreadable:
        return "The file is not a readable zip archive; pack the extension again with \"gs pack\".";
    case Code::ArchiveTooManyEntries:
        return "Keep the package under 4096 files.";
    case Code::ArchiveEntryTooLarge:
        return "Keep every file in the package under 64 MiB.";
    case Code::ArchiveTooLarge:
        return "Keep the unpacked package under 256 MiB and its files no more than 100 times smaller packed than "
               "unpacked.";
    case Code::ArchiveUnsafePath:
        return "Use relative paths with forward slashes, without \"..\", drive letters, characters Windows forbids "
               "or reserved names such as CON or NUL, at most 260 bytes long with names of at most 255 bytes.";
    case Code::ArchiveLink:
        return "Put the files themselves into the package instead of links to them.";
    case Code::ArchiveEncrypted:
        return "Pack the extension without a password.";
    case Code::ArchiveNameClash:
        return "Give files and folders names that differ by more than letter case; Windows treats them as the same.";
    case Code::ArchiveCorrupt:
        return "The package is damaged or uses an unsupported compression; pack the extension again with \"gs pack\".";
    case Code::ArchiveWriteFailed:
        return "Check that the destination folder is writable and has free space.";
    case Code::ManifestMissing:
        return "Put manifest.json in the top folder of the extension.";
    case Code::FileMissing:
        return "Add the file to the extension or fix the path; paths start at the top folder and letter case must "
               "match.";
    case Code::FilterSettingMismatch:
        return "Give the setting the type of the filter parameter it controls: number or integer for float, integer "
               "for int, boolean for bool.";
    case Code::InstallMismatch:
        return "Install the extension from its package instead of copying folders; the folders are named after the "
               "id and version in its manifest.";
    case Code::TextureUnreadable:
        return "Save the texture as a PNG of at most 8192 by 8192 pixels.";
    case Code::FilterCompileFailed:
        return "Fix the HLSL error the compiler reports; its line numbers refer to your file.";
    case Code::ConsentRequired:
        return "This version asks for permissions or dependencies you have not allowed yet. Turn the extension on "
               "to allow them.";
    case Code::BundleIndexMissing:
        return "Put bundle.json at the root of the bundle.";
    case Code::BundlePackageMissing:
        return "Add the package at the path shown, or remove the extension from bundle.json.";
    case Code::BundlePackageMismatch:
        return "Pack the package whose id and version bundle.json names.";
    case Code::BundleBuiltinMissing:
        return "This bundle needs a built-in extension that this GameScrcpy does not have; update GameScrcpy or take "
               "the extension out of the bundle.";
    case Code::ProfileNameInvalid:
        return "Name the profile with letters, digits, hyphens and underscores, 64 characters at most; others refer "
               "to it as \"<extension id>/<name>\".";
    case Code::ProfileTargetInvalid:
        return "Write the target as \"<extension id>/<profile name>\", such as \"alice.shooter-pack/standard\".";
    case Code::ProfileInvalid:
        return "Make the file a valid gamescrcpy.profile document; the detail names the first problem.";
    case Code::PatchInvalid:
        return "Make the file a valid gamescrcpy.profile-patch document whose result is still a valid profile; the "
               "detail names the first problem.";
    case Code::PatchTargetMissing:
        return "The profile, control, command or state the patch changes is not there; check the target and the "
               "ids, or turn on the extension that provides the profile.";
    case Code::NativeDllInvalid:
        return "Point \"dll\" at a .dll file inside the package.";
    case Code::NativeNameInvalid:
        return "Start the name with a lowercase letter and use letters and digits only, 64 characters at most, such "
               "as \"now\" or \"readSensor\"; scripts call a node as ext.<extension>.<name>(...).";
    case Code::NativeTypeInvalid:
        return "Use one of the types boolean, number, string, point, region, color, duration and json.";
    case Code::NativePermissionUndeclared:
        return "List the permission the node needs in \"permissions\" with a reason, so the user can allow it.";
    case Code::NativeLoadFailed:
        return "The DLL could not be loaded or did not start as gamescrcpy_ext.h describes; build it as a 64-bit DLL "
               "against the same ABI version and put the DLLs it needs next to it.";
    case Code::NativeMismatch:
        return "Make the plugin that gs_ext_main gives offer the touch methods, nodes, attachments and behaviors the "
               "manifest lists, with the same names, types, slots, fingers and frames.";
    case Code::NativeCrashed:
        return "The DLL stopped working three times within a minute, so the extension was turned off; turn it on "
               "again on the Extensions page to try again, or update it.";
    case Code::AuthorKeyInvalid:
        return "Put the second line of your minisign public key file (56 characters starting with \"RW\") in "
               "\"authorKey\".";
    case Code::NativeRefused:
        return "The package is not installed: its native code reaches into other programs, a virus scan found a "
               "threat, it cannot be read, or its signature does not match its files.";
    case Code::ScriptNameInvalid:
        return "Name the script with lowercase letters, digits and hyphens, 32 characters at most, such as "
               "\"helper\" or \"auto-pick\"; panels refer to it by this name.";
    case Code::ScriptEntryInvalid:
        return "Point \"entry\" at a .ts or .js file inside the package, such as \"scripts/helper.ts\".";
    case Code::PanelNameInvalid:
        return "Name the panel with lowercase letters, digits and hyphens, 32 characters at most, such as \"stats\"; "
               "logic draws it with ui.panel(\"<name>\"). Only a panel shown in the right-click menu may be named "
               "\"menu\".";
    case Code::NativeParamInvalid:
        return "Give the parameter a default of its type within min and max (a number, a whole number, true or "
               "false, one of its options, a key name, [x, y], [x, y, r] or [x, y, w, h], a list of 2 to 16 [x, y] "
               "points with rising x, or #RRGGBB), keep min at or below max, step positive, and min above 0 for a "
               "log scale.";
    case Code::NativeParamUnused:
        return "Remove the field: it does not apply to this parameter type (min, max, step, unit and log are for "
               "numbers, options for choices, shape for regions).";
    case Code::NativeTargetUnknown:
        return "Use \"*\" or the types of the profile format, such as \"tap\", \"hold\", \"wasd\", \"camera\" or "
               "\"behavior\"; other names never match a component.";
    case Code::NativeModuleFailed:
        return "An attachment or behavior of the DLL failed three times within 10 seconds, so the extension was turned "
               "off; turn it on again on the Extensions page to try again, or update it.";
    case Code::TourTargetInvalid:
        return "Point a step at \"card\", \"device\" (only when the extension provides devices), \"page:\" and one of "
               "its page panels or \"settings:\" and one of its settings panels, or leave the target out.";
    case Code::SpeechEngineInvalid:
        return "A speech engine names a say job taking text, voice (strings), rate and volume (numbers), a listen job "
               "taking phrases (json), language (string) and confidence (number), and a voices node without "
               "parameters that returns json; it needs at least say or listen.";
    case Code::InputNameInvalid:
        return "Name an input source with a lowercase letter followed by lowercase letters and digits, and its slots "
               "with letters, digits, _ and -, 32 characters each at most; profiles bind a slot as "
               "Ext.<extension id>.<source>.<slot>.";
    case Code::ServiceSchemaInvalid:
        return "Write input and output as JSON Schema objects of at most 16 KiB and 16 levels, using only type, "
               "properties, required, items, enum, minimum, maximum, maxLength, title and description.";
    case Code::ServiceTargetInvalid:
        return "Give each service either script, naming one of the extension's scripts with run \"app\" that calls "
               "ext.provide, or node, naming one of its native nodes that takes one json value and returns json.";
    case Code::NativeArchitectureUnknown:
        return "Name each DLL by the processor it is built for: \"x64\" or \"arm64\"; other names are ignored.";
    case Code::NativeArchitectureMissing:
        return "This extension has no DLL for the processor of this computer; ask its author for one built for it, "
               "listed under that name in \"dll\".";
    case Code::NativeMachineMismatch:
        return "Build each DLL for the processor it is listed under in \"dll\" (x64 or arm64), or list it under the "
               "right one.";
    case Code::NativeEntryMissing:
        return "Export gs_ext_main from the DLL (GS_EXT_EXPORT in gamescrcpy_ext.h); a DLL that only exports "
               "gs_ext_entry was built with an old SDK and has to be built again with the current one.";
    case Code::SignatureInvalid:
        return "The files no longer match SHA512SUMS and its signature; get the package from its author again, or "
               "sign it again with gs pack --sign.";
    case Code::SignatureMissing:
        return "The installed version is signed by its author and this one is not; install updates only as the "
               "author publishes them, signed with the same key.";
    case Code::PublisherChanged:
        return "This package is signed with another key than the installed version; to accept the new key, remove the "
               "extension and install the package again.";
    case Code::SigningKeyMismatch:
        return "Put the public key of the secret key you sign with in \"authorKey\"; gs ext keygen prints it.";
    case Code::CliCommandInvalid:
        return "Name the command with lowercase letters, digits and hyphens, 32 characters at most, such as \"flash\"; "
               "let job name one of the extension's native jobs and params only that job's parameters, with defaults "
               "of their type; json, hosted and help are options of gs itself. It runs as gs ext <extension> <name> "
               "--<parameter> <value>.";
    case Code::ConverterInvalid:
        return "Write from and to as profile, task, recording or a file extension of 1 to 16 lowercase letters and "
               "digits without the dot, exactly one of them a GameScrcpy format, and list in extensions the file "
               "extensions an importing converter reads, written the same way.";
    case Code::AiProviderInvalid:
        return "An AI provider names a chat job of the extension that takes one parameter, request (json), and "
               "returns json, and a models node without parameters that returns json.";
    case Code::VisionEngineInvalid:
        return "A vision engine names what it recognizes in kinds: one or more of \"ocr\", \"detect\" and "
               "\"classify\", each once; its DLL offers a gs_ext_vision_engine of the same name that recognizes them.";
    case Code::LocaleInvalid:
        return "Write \"locale\" as a language code with an optional region, such as \"ja\" or \"zh_TW\"; \"en\" and "
               "\"zh_CN\" belong to GameScrcpy. Point \"translations\" at a compiled Qt translation (.qm) in the "
               "package: GameScrcpy and gs pack do not compile .ts files, so run Qt's lrelease on yours first "
               "(lrelease ja.ts -qm ja.qm).";
    case Code::PermissionPathsFixed:
        return "Fixed paths give the extension nothing: name its folders in \"folders\" and open them with "
               "files.folder(name); the user picks each real folder the first time.";
    case Code::GameScrcpyVersionMissing:
        return "Write the GameScrcpy version you built the extension against, such as \"gamescrcpy\": \"2.1\".";
    case Code::PublisherNotRemembered:
        return "Allow writing in the extensions folder, or the next update of this extension asks about its key again.";
    case Code::InstallRollbackFailed:
        return "The old version is kept in the staging folder named in the error; move it back into place by hand, or "
               "install the extension again once the folder can be written.";
    case Code::FolderUnreadable:
        return "Close the program that holds the folder, or start GameScrcpy again.";
    case Code::Cancelled:
        return "Start the install again when you want it to finish.";
    }
    return "";
}

std::string_view severityName(Severity severity) noexcept
{
    switch (severity) {
    case Severity::Error:
        return "error";
    case Severity::Warning:
        return "warning";
    case Severity::Notice:
        return "notice";
    }
    return "error";
}

bool hasErrors(const std::vector<Diagnostic>& diagnostics) noexcept
{
    return std::ranges::any_of(diagnostics,
                               [](const Diagnostic& diagnostic) { return diagnostic.severity == Severity::Error; });
}

}
