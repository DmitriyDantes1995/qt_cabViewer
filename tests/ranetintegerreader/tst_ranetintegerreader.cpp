#include <QtTest>

#include "ranetintegerreader.h"

class NumericTarget : public QObject
{
    Q_OBJECT
    Q_PROPERTY(double gaugeValue READ gaugeValue WRITE setGaugeValue)
    Q_PROPERTY(int numericValue READ numericValue WRITE setNumericValue)

public:
    double gaugeValue() const { return m_gaugeValue; }
    int numericValue() const { return m_numericValue; }

    void setGaugeValue(double value) { m_gaugeValue = value; }
    void setNumericValue(int value) { m_numericValue = value; }

private:
    double m_gaugeValue = -1.0;
    int m_numericValue = -1;
};

class RanetIntegerReaderTest : public QObject
{
    Q_OBJECT

private slots:
    void readsUint16AtByteOffset_data();
    void readsUint16AtByteOffset();
    void readsNativeLittleEndianBytes();
    void preservesUint16ForNumericProperties();
    void updatesNumericProperty();
    void readsUint32();
    void rejectsOutOfBoundsRead();
    void validatesRangesForAllRanetTypes();
};

void RanetIntegerReaderTest::readsUint16AtByteOffset_data()
{
    QTest::addColumn<quint16>("sourceValue");

    QTest::newRow("zero") << quint16(0);
    QTest::newRow("above-signed-maximum") << quint16(32768);
    QTest::newRow("maximum") << quint16(65535);
}

void RanetIntegerReaderTest::readsUint16AtByteOffset()
{
    QFETCH(quint16, sourceValue);

    QByteArray sharedMemory(96, '\0');
    constexpr qsizetype byteOffset = 81;
    std::memcpy(sharedMemory.data() + byteOffset,
                &sourceValue,
                sizeof(sourceValue));

    const QVariant result = RanetIntegerReader::readValue(
        sharedMemory.constData(),
        sharedMemory.size(),
        byteOffset,
        QStringLiteral("uint16")
        );

    QVERIFY(result.isValid());
    QCOMPARE(result.value<quint16>(), sourceValue);
    QCOMPARE(result.toUInt(), uint(sourceValue));
}

void RanetIntegerReaderTest::preservesUint16ForNumericProperties()
{
    const quint16 sourceValue = 65535;
    const QVariant value = RanetIntegerReader::readValue(
        &sourceValue,
        sizeof(sourceValue),
        0,
        QStringLiteral("uint16")
        );

    NumericTarget target;
    QVERIFY(target.setProperty("gaugeValue", value));
    QVERIFY(target.setProperty("numericValue", value));
    QCOMPARE(target.gaugeValue(), 65535.0);
    QCOMPARE(target.numericValue(), 65535);
}

void RanetIntegerReaderTest::readsNativeLittleEndianBytes()
{
    const char sharedMemory[] = {char(0x34), char(0x12)};
    const QVariant value = RanetIntegerReader::readValue(
        sharedMemory,
        sizeof(sharedMemory),
        0,
        QStringLiteral("uint16")
        );

    QCOMPARE(value.toUInt(), 0x1234u);
}

void RanetIntegerReaderTest::updatesNumericProperty()
{
    quint16 sharedValue = 0;
    NumericTarget target;

    QVariant value = RanetIntegerReader::readValue(
        &sharedValue,
        sizeof(sharedValue),
        0,
        QStringLiteral("uint16")
        );
    QVERIFY(target.setProperty("gaugeValue", value));
    QCOMPARE(target.gaugeValue(), 0.0);

    sharedValue = 65535;
    value = RanetIntegerReader::readValue(
        &sharedValue,
        sizeof(sharedValue),
        0,
        QStringLiteral("uint16")
        );
    QVERIFY(target.setProperty("gaugeValue", value));
    QCOMPARE(target.gaugeValue(), 65535.0);
}

void RanetIntegerReaderTest::readsUint32()
{
    const quint32 sourceValue = 0xfedcba98u;
    const QVariant result = RanetIntegerReader::readValue(
        &sourceValue,
        sizeof(sourceValue),
        0,
        QStringLiteral("uint32")
        );

    QVERIFY(result.isValid());
    QCOMPARE(result.value<quint32>(), sourceValue);
}

void RanetIntegerReaderTest::rejectsOutOfBoundsRead()
{
    const QByteArray sharedMemory(2, '\0');
    const QVariant result = RanetIntegerReader::readValue(
        sharedMemory.constData(),
        sharedMemory.size(),
        1,
        QStringLiteral("uint16")
        );

    QVERIFY(!result.isValid());
}

void RanetIntegerReaderTest::validatesRangesForAllRanetTypes()
{
    const QByteArray sharedMemory(8, '\0');

    QVERIFY(RanetIntegerReader::isReadable(
        sharedMemory.constData(), sharedMemory.size(), 0, sizeof(float)));
    QVERIFY(RanetIntegerReader::isReadable(
        sharedMemory.constData(), sharedMemory.size(), 7, 1));
    QVERIFY(!RanetIntegerReader::isReadable(
        sharedMemory.constData(), sharedMemory.size(), -1, 1));
    QVERIFY(!RanetIntegerReader::isReadable(
        sharedMemory.constData(), sharedMemory.size(), 8, 1));
    QVERIFY(!RanetIntegerReader::isReadable(
        sharedMemory.constData(), sharedMemory.size(), 6, sizeof(quint32)));
    QVERIFY(!RanetIntegerReader::isReadable(
        nullptr, sharedMemory.size(), 0, 1));
}

QTEST_MAIN(RanetIntegerReaderTest)

#include "tst_ranetintegerreader.moc"
