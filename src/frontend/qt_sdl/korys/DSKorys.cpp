// korys kool konsoles: the DS app's own pieces.
#include "DSKorys.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QMenu>
#include <QMenuBar>
#include <QMutex>
#include <QTimer>

#include <SDL2/SDL.h>

#include "../Config.h"

namespace Korys
{
std::atomic<double> FPS{0.0};

namespace
{
QMutex s_lock;
QString s_title;

quint16 LE16(const QByteArray& b, int at) { return quint16(quint8(b[at]) | (quint8(b[at + 1]) << 8)); }
quint32 LE32(const QByteArray& b, int at) { return quint32(LE16(b, at)) | (quint32(LE16(b, at + 2)) << 16); }

// CRC-16/MODBUS, as the DS header uses for itself (0x000..0x15D, stored at 0x15E)
quint16 Crc16(const char* data, int len)
{
  quint16 crc = 0xFFFF;
  for (int i = 0; i < len; i++)
  {
    crc ^= quint8(data[i]);
    for (int k = 0; k < 8; k++)
      crc = (crc & 1) ? quint16((crc >> 1) ^ 0xA001) : quint16(crc >> 1);
  }
  return crc;
}
}  // namespace

void SetTitle(const QString& name)
{
  QMutexLocker l(&s_lock);
  s_title = name;
}

QString Title()
{
  QMutexLocker l(&s_lock);
  return s_title;
}

namespace
{
QString s_pad;  // UI thread only
std::function<void(const QString&, bool)> s_onPad;
}  // namespace

void PadChanged(const QString& name)
{
  QMetaObject::invokeMethod(
      qApp,
      [name] {
        const QString was = s_pad;
        s_pad = name;
        if (!s_onPad)
          return;
        if (!was.isEmpty())
          s_onPad(was, false);
        if (!name.isEmpty())
          s_onPad(name, true);
      },
      Qt::QueuedConnection);
}

void OnPad(std::function<void(const QString& name, bool connected)> handler)
{
  s_onPad = std::move(handler);
  if (s_onPad && !s_pad.isEmpty())
    s_onPad(s_pad, true);
}

QString PadName() { return s_pad; }

void TestPad()
{
#if SDL_VERSION_ATLEAST(2, 24, 0)
  const int seconds = qEnvironmentVariableIntValue("KONSOLE_TEST_PAD");
  if (seconds <= 0)
    return;
  QTimer::singleShot(4000, qApp, [seconds] {
    SDL_VirtualJoystickDesc desc;
    SDL_zero(desc);
    desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    desc.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
    desc.naxes = SDL_CONTROLLER_AXIS_MAX;
    desc.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
    desc.name = "Korys Test Pad";
    const int index = SDL_JoystickAttachVirtualEx(&desc);
    if (index < 0)
      return;
    const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(index);
    QTimer::singleShot(seconds * 1000, qApp, [id] {
      for (int i = 0; i < SDL_NumJoysticks(); i++)
        if (SDL_JoystickGetDeviceInstanceID(i) == id)
          SDL_JoystickDetachVirtual(i);
    });
  });
#endif
}

QString Summary()
{
  Config::Table cfg = Config::GetGlobalTable();
  const int renderer = cfg.GetInt("3D.Renderer");
  return QStringLiteral("scale=%1x renderer=%2 jit=%3 vsync=%4 audiosync=%5")
      .arg(cfg.GetInt("3D.GL.ScaleFactor"))
      .arg(renderer == 0 ? "soft" : renderer == 1 ? "gl" : "glcompute")
      .arg(cfg.GetBool("JIT.Enable") ? 1 : 0)
      .arg(cfg.GetBool("Screen.VSync") ? 1 : 0)
      .arg(cfg.GetBool("AudioSync") ? 1 : 0);
}

Konsole::GameInfo ReadNDS(const QString& path)
{
  Konsole::GameInfo info;
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly))
  {
    info.error = QStringLiteral("Couldn't open “%1”.").arg(QFileInfo(path).fileName());
    return info;
  }
  const QByteArray h = f.read(0x200);
  if (h.size() < 0x200 || Crc16(h.constData(), 0x15E) != LE16(h, 0x15E))
  {
    info.error = QStringLiteral("“%1” isn't a DS game, or it's damaged.").arg(QFileInfo(path).fileName());
    return info;
  }
  info.ok = true;
  info.id = QString::fromLatin1(h.mid(0x0C, 4)).trimmed();
  info.name = QString::fromLatin1(h.mid(0x00, 12)).trimmed();  // fallback: the short header title

  const quint32 bannerAt = LE32(h, 0x68);
  if (bannerAt && f.seek(bannerAt))
  {
    const QByteArray b = f.read(0x840);
    if (b.size() >= 0x440)
    {
      // English title (language 1): up to 3 lines "Title\nSubtitle\nPublisher"
      const QString t = QString::fromUtf16(reinterpret_cast<const char16_t*>(b.constData() + 0x340), 0x80)
                            .section(QChar(0), 0, 0);
      QStringList lines = t.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
      for (QString& l : lines)
        l = l.trimmed();
      if (lines.size() >= 3)
        info.name = lines[0] + QLatin1Char(' ') + lines[1];
      else if (!lines.isEmpty())
        info.name = lines[0];

      // the 32×32 icon: 4 bpp, 8×8 tiles, BGR555 palette, colour 0 = see-through
      QRgb pal[16];
      for (int i = 0; i < 16; i++)
      {
        const quint16 c = LE16(b, 0x220 + i * 2);
        const int r = (c & 31) * 255 / 31, g = ((c >> 5) & 31) * 255 / 31, bl = ((c >> 10) & 31) * 255 / 31;
        pal[i] = i == 0 ? qRgba(0, 0, 0, 0) : qRgb(r, g, bl);
      }
      QImage icon(32, 32, QImage::Format_ARGB32);
      for (int ty = 0; ty < 4; ty++)
        for (int tx = 0; tx < 4; tx++)
          for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++)
            {
              const quint8 v = quint8(b[0x20 + (ty * 4 + tx) * 32 + y * 4 + x / 2]);
              icon.setPixel(tx * 8 + x, ty * 8 + y, pal[(x & 1) ? (v >> 4) : (v & 15)]);
            }
      // crisp pixels: blow up without smoothing (the home screen then scales the big one down)
      info.art = icon.scaled(256, 256, Qt::IgnoreAspectRatio, Qt::FastTransformation);
    }
  }
  return info;
}
void TestMenus(QMenuBar* bar)
{
  const int seconds = qEnvironmentVariableIntValue("KONSOLE_TEST_MENUS");
  if (seconds <= 0 || !bar)
    return;
  QTimer::singleShot(seconds * 1000, bar, [bar] {
    for (QAction* top : bar->actions())
    {
      QMenu* menu = top->menu();
      if (!menu)
        continue;
      emit menu->aboutToShow();
      Konsole::Log(QStringLiteral("menu %1").arg(Konsole::Quote(menu->title())));
      for (QAction* a : menu->actions())
        if (!a->isSeparator())
          Konsole::Log(QStringLiteral("menu   item=%1 keys=%2 enabled=%3 checked=%4")
                           .arg(Konsole::Quote(a->text()), a->shortcut().toString())
                           .arg(a->isEnabled() ? 1 : 0)
                           .arg(a->isCheckable() ? (a->isChecked() ? "yes" : "no") : "-"));
    }
    // KONSOLE_TEST_TRIGGER="Save State,Pause,Back to Home": then click those items, 2 s apart
    int at = 0;
    for (const QString& name : qEnvironmentVariable("KONSOLE_TEST_TRIGGER").split(QLatin1Char(','), Qt::SkipEmptyParts))
      QTimer::singleShot(2000 * ++at, bar, [bar, name] {
        for (QAction* top : bar->actions())
          if (QMenu* menu = top->menu())
          {
            emit menu->aboutToShow();
            for (QAction* a : menu->actions())
              if (a->text() == name)
              {
                Konsole::Log(QStringLiteral("menu click=%1").arg(Konsole::Quote(name)));
                a->trigger();
                return;
              }
          }
      });
  });
}
}  // namespace Korys
