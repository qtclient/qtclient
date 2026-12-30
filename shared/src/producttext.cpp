#include "producttext.h"

#include <QRegularExpression>

namespace tibia::shared {

QString withVendorNames(QString text, const QString& productName, const QString& companyName)
{
    if (!productName.isEmpty() && text.contains(QLatin1String("Tibia"))) {
        static const QRegularExpression product(QStringLiteral("(?<!Embrace of )(?<!Royal )\\bTibia\\b(?! [Cc]oin)"));
        text.replace(product, productName);
    }
    if (!companyName.isEmpty() && text.contains(QLatin1String("CipSoft"))) {
        static const QRegularExpression company(QStringLiteral("\\bCipSoft\\b"));
        text.replace(company, companyName);
    }
    return text;
}

}
