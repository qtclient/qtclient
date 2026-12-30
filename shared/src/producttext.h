#pragma once

#include <QString>

namespace tibia::shared {

/// qtclient: `text` naming `productName` where CIP's texts name the client and the
/// game "Tibia", and `companyName` where they name CipSoft. Names of game content stay (Tibia Coins, Embrace of Tibia, the
/// Royal Tibia Mail): the server and the store use them.
QString withVendorNames(QString text, const QString& productName, const QString& companyName);

}
