#pragma once

// The texts of a market object's details (MarketAssetInfo): the wire and the details list order
// them differently from the message's fields.

#include <protocol.pb.h>

#include <array>
#include <string>

namespace tibia::protocol {

/// The texts in the order of the wire.
inline std::array<const std::string*, 26> marketAssetInfo(const ::tibia::protobuf::protocol::MarketAssetInfo& info)
{
    return {
        &info.value1(), &info.value2(), &info.value3(), &info.value4(),
        &info.value5(), &info.value6(), &info.value7(), &info.value8(),
        &info.value9(), &info.value10(), &info.value11(), &info.value12(),
        &info.value13(), &info.value14(), &info.value15(), &info.value17(),
        &info.value16(), &info.value18(), &info.value19(), &info.value20(),
        &info.value21(), &info.value22(), &info.value24(), &info.value25(),
        &info.value26(), &info.value23(),
    };
}

/// Sets the texts in the order of the wire; `read` fills one text and may fail.
template<typename Read>
bool setMarketAssetInfo(::tibia::protobuf::protocol::MarketAssetInfo& info, Read&& read)
{
    for (std::string* text : {
        info.mutable_value1(), info.mutable_value2(), info.mutable_value3(), info.mutable_value4(),
        info.mutable_value5(), info.mutable_value6(), info.mutable_value7(), info.mutable_value8(),
        info.mutable_value9(), info.mutable_value10(), info.mutable_value11(), info.mutable_value12(),
        info.mutable_value13(), info.mutable_value14(), info.mutable_value15(), info.mutable_value17(),
        info.mutable_value16(), info.mutable_value18(), info.mutable_value19(), info.mutable_value20(),
        info.mutable_value21(), info.mutable_value22(), info.mutable_value24(), info.mutable_value25(),
        info.mutable_value26(), info.mutable_value23() }) {
        if (!read(*text))
            return false;
    }
    return true;
}

}
