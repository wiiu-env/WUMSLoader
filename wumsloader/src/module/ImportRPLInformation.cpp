#include "ImportRPLInformation.h"
#include <cstring>
namespace WUMSLoader::Modules {
ImportRPLInformation::ImportRPLInformation(const std::string_view name) {
    this->mName = name;
}

ImportRPLInformation::~ImportRPLInformation() = default;

[[nodiscard]] const std::string &ImportRPLInformation::getName() const {
    return mName;
}

[[nodiscard]] std::string_view ImportRPLInformation::getRPLName() const {
    static constexpr std::string_view prefix = "._import_";

    if (mName.length() > prefix.length()) {
        return std::string_view(mName).substr(prefix.length());
    }

    return mName;
}

[[nodiscard]] bool ImportRPLInformation::isData() const {
    static constexpr std::string_view prefix = ".dimport_";
    return mName.starts_with(prefix);
}
} // namespace WUMSLoader::Modules