#include "hd/convert.hpp"

#include "hd/archive.hpp"

namespace hd {

ConvertReport convert_all(const std::string& game_dir, const std::string& out_dir, const Progress& progress) {
    (void)game_dir;
    (void)out_dir;
    (void)progress;
    return {false, "not implemented"};
}

}  // namespace hd
