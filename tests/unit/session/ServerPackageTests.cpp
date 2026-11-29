// The server build that ships next to GameScrcpy.exe (SRV-009).
//
//   The APK comes from android/: gradlew :server:assembleRelease. This program exits with 77 and
//   says why when it is not there, so CTest reports a skip instead of a pass. The Android job of
//   CI checks the size of the APK it just built.

#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <system_error>

int main(int argc, char** argv)
{
    const std::filesystem::path package = GS_SERVER_PACKAGE_FILE;
    std::error_code error;
    if (!std::filesystem::exists(package, error)) {
        std::printf("gs_server_package_tests: skipped; no server build at %s "
                    "(run gradlew :server:assembleRelease)\n",
                    package.string().c_str());
        return 77;
    }
    doctest::Context context(argc, argv);
    return context.run();
}

TEST_CASE("SRV-009: the server build stays under 320 KB")
{
    const std::filesystem::path package = GS_SERVER_PACKAGE_FILE;
    std::error_code error;
    const std::uintmax_t bytes = std::filesystem::file_size(package, error);
    REQUIRE_MESSAGE(!error, "cannot read " << package.string() << ": " << error.message());
    MESSAGE("server build: " << bytes << " bytes");
    CHECK(bytes > 0U);
    CHECK(bytes < 320U * 1024U);
}
