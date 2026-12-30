#include "HidTransport.h"

#include "hidapi/hidapi.h"
#include <cstring>

HidTransport::HidTransport(unsigned short vid, unsigned short pid, QObject *parent)
    : ITransport(parent), m_vid(vid), m_pid(pid), m_device(0)
{
    m_pollTimer.setInterval(5);
    connect(&m_pollTimer, &QTimer::timeout, this, &HidTransport::poll);
}

HidTransport::~HidTransport()
{
    close();
}

bool HidTransport::open(QString *error)
{
    if (m_device) return true;
    if (hid_init() != 0) {
        if (error) *error = QStringLiteral("HID 初始化失败");
        return false;
    }
    m_device = hid_open(m_vid, m_pid, 0);
    if (!m_device) {
        if (error) *error = QStringLiteral("未找到 HID 设备 %1:%2")
            .arg(m_vid, 4, 16, QLatin1Char('0')).arg(m_pid, 4, 16, QLatin1Char('0'));
        return false;
    }
    m_pollTimer.start();
    return true;
}

void HidTransport::close()
{
    m_pollTimer.stop();
    if (m_device) {
        hid_close(m_device);
        m_device = 0;
        emit closed();
    }
}

bool HidTransport::isOpen() const
{
    return m_device != 0;
}

bool HidTransport::write(const QByteArray &data, QString *error)
{
    if (!m_device) {
        if (error) *error = QStringLiteral("HID 未连接");
        return false;
    }
    int offset = 0;
    while (offset < data.size()) {
        const int length = qMin(64, data.size() - offset);
        unsigned char report[65];
        std::memset(report, 0, sizeof(report));
        report[0] = 0;
        std::memcpy(report + 1, data.constData() + offset, static_cast<size_t>(length));
        if (hid_write(m_device, report, static_cast<size_t>(length + 1)) < 0) {
            if (error) *error = QString::fromWCharArray(hid_error(m_device));
            close();
            return false;
        }
        offset += length;
    }
    return true;
}

QString HidTransport::description() const
{
    return QStringLiteral("USB-HID %1:%2").arg(m_vid, 4, 16, QLatin1Char('0'))
        .arg(m_pid, 4, 16, QLatin1Char('0'));
}

QStringList HidTransport::devices()
{
    QStringList result;
    if (hid_init() != 0) return result;
    hid_device_info *first = hid_enumerate(0, 0);
    for (hid_device_info *item = first; item; item = item->next) {
        result.append(QStringLiteral("VID=0x%1 PID=0x%2 %3 %4")
            .arg(item->vendor_id, 4, 16, QLatin1Char('0'))
            .arg(item->product_id, 4, 16, QLatin1Char('0'))
            .arg(QString::fromWCharArray(item->manufacturer_string ? item->manufacturer_string : L""))
            .arg(QString::fromWCharArray(item->product_string ? item->product_string : L"")));
    }
    hid_free_enumeration(first);
    return result;
}

void HidTransport::poll()
{
    if (!m_device) return;
    unsigned char bytes[64];
    const int count = hid_read_timeout(m_device, bytes, sizeof(bytes), 0);
    if (count > 0) {
        emit bytesReceived(QByteArray(reinterpret_cast<const char *>(bytes), count));
    } else if (count < 0) {
        emit transportError(QString::fromWCharArray(hid_error(m_device)));
        close();
    }
}
