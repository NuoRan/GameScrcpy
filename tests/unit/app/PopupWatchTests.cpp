#include "InputFocus.h"
#include "PopupWatch.h"

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QObject>
#include <QPointer>
#include <QString>

#include <utility>
#include <vector>

using gs::app::inputFocused;
using gs::app::PopupWatch;

namespace {

class FakeOverlay final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool popupOpen READ popupOpen WRITE setPopupOpen NOTIFY popupOpenChanged)

public:
    [[nodiscard]] bool popupOpen() const { return m_open; }

    void setPopupOpen(bool open)
    {
        if (open == m_open) {
            return;
        }
        m_open = open;
        emit popupOpenChanged();
    }

signals:
    void popupOpenChanged();

private:
    bool m_open = false;
};

class PlainOverlay final : public QObject
{
    Q_OBJECT

public:
    bool open = false;
};

class QuietOverlay final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool popupOpen READ popupOpen WRITE setPopupOpen)

public:
    [[nodiscard]] bool popupOpen() const { return m_open; }

    void setPopupOpen(bool open) { m_open = open; }

private:
    bool m_open = false;
};

}

TEST_CASE("R12: the key map lets go while the mirror overlay has a popup open and comes back when it closes")
{
    CHECK(inputFocused(false, false));
    CHECK_FALSE(inputFocused(false, true));
    CHECK_FALSE(inputFocused(true, false));
    CHECK_FALSE(inputFocused(true, true));
}

TEST_CASE("R12: an overlay popup watched through its own name tells every change to the window that owns it")
{
    FakeOverlay overlay;
    PopupWatch watch;
    std::vector<int> changes;
    watch.watch(&overlay, &overlay, [&changes] { changes.push_back(static_cast<int>(changes.size()) + 1); });
    CHECK(watch.watched());
    CHECK_FALSE(watch.open());

    overlay.setPopupOpen(true);
    CHECK(watch.open());
    CHECK(changes == std::vector<int>{1});

    overlay.setPopupOpen(false);
    CHECK_FALSE(watch.open());
    CHECK(changes == std::vector<int>{1, 2});

    watch.clear();
    CHECK_FALSE(watch.watched());
    CHECK_FALSE(watch.open());
    overlay.setPopupOpen(true);
    CHECK(changes == std::vector<int>{1, 2});
}

TEST_CASE("R12: an overlay that carries no popup member is closed and silent, and watching it does not complain")
{
    PlainOverlay overlay;
    PopupWatch watch;
    bool told = false;
    watch.watch(&overlay, &overlay, [&told] { told = true; });
    CHECK_FALSE(watch.watched());
    CHECK_FALSE(watch.open());
    overlay.open = true;
    CHECK_FALSE(watch.open());
    CHECK_FALSE(told);

    PopupWatch empty;
    empty.watch(nullptr, &overlay, [&told] { told = true; });
    CHECK_FALSE(empty.watched());
    CHECK_FALSE(empty.open());
    CHECK_FALSE(told);
}

TEST_CASE("R12: watching a second overlay drops the first one so a replaced overlay cannot move the key map")
{
    FakeOverlay first;
    FakeOverlay second;
    PopupWatch watch;
    int told = 0;
    watch.watch(&first, &first, [&told] { ++told; });
    watch.watch(&second, &second, [&told] { ++told; });
    first.setPopupOpen(true);
    CHECK(told == 0);
    CHECK_FALSE(watch.open());
    second.setPopupOpen(true);
    CHECK(told == 1);
    CHECK(watch.open());
}

TEST_CASE("R12: an overlay whose popup member cannot announce changes is still read, so its value alone keeps the key map back")
{
    QuietOverlay overlay;
    PopupWatch watch;
    bool told = false;
    watch.watch(&overlay, &overlay, [&told] { told = true; });
    CHECK(watch.watched());
    CHECK_FALSE(watch.open());
    overlay.setPopupOpen(true);
    CHECK(watch.open());
    CHECK_FALSE(told);
    watch.clear();
    CHECK_FALSE(watch.open());
}

#include "PopupWatchTests.moc"