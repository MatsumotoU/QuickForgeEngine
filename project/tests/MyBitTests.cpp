// 利用側の公開 PCH だけで数学ライブラリを使えることも検証する
#include <iostream>

/// @brief 指定ビットの設定と解除を検証する
int MyBitTests() {
    QFE::MATH::Bit32 bits{};

    // 指定したビットだけが有効になることを確認する
    bits.SetBit(3);

    if (bits.value != 8u) {
        std::cout << "SetBit failed" << std::endl;
        return 1;
    }

    // 設定したビットを解除できることを確認する
    bits.ClearBit(3);

    if (bits.value != 0u) {
        std::cout << "ClearBit failed" << std::endl;
        return 2;
    }

    std::cout << "MyBitTests passed!" << std::endl;
    return 0;
}
