#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <QByteArray>
#include <QString>
#include <QTemporaryDir>

#include <memory>

namespace {

class DataFolderPerCase final : public doctest::IReporter
{
public:
    explicit DataFolderPerCase(const doctest::ContextOptions&) {}

    void report_query(const doctest::QueryData&) override {}
    void test_run_start() override {}
    void test_run_end(const doctest::TestRunStats&) override {}

    void test_case_start(const doctest::TestCaseData&) override
    {
        m_folder = std::make_unique<QTemporaryDir>();
        if (m_folder->isValid()) {
            qputenv("GS_DATA_DIR", m_folder->path().toUtf8());
        }
    }

    void test_case_reenter(const doctest::TestCaseData&) override {}
    void test_case_end(const doctest::CurrentTestCaseStats&) override {}
    void test_case_exception(const doctest::TestCaseException&) override {}
    void subcase_start(const doctest::SubcaseSignature&) override {}
    void subcase_end() override {}
    void log_assert(const doctest::AssertData&) override {}
    void log_message(const doctest::MessageData&) override {}
    void test_case_skipped(const doctest::TestCaseData&) override {}

private:
    std::unique_ptr<QTemporaryDir> m_folder;
};

}

DOCTEST_REGISTER_LISTENER("data folder per case", 1000, DataFolderPerCase);
