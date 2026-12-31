#include "mil1553/compat.hpp"
#include "mil1553/mch_api.hpp"

#include <cstring>
#include <iostream>

namespace {

int failures = 0;

#define CHECK(condition)                                                                      \
    do {                                                                                      \
        if (!(condition)) {                                                                   \
            std::cerr << __FILE__ << ":" << __LINE__ << " CHECK failed: " #condition "\n";    \
            ++failures;                                                                       \
        }                                                                                     \
    } while (false)

void test_command_helpers() {
    usint command = 0;
    CHECK(Command_Word_MCH(1, RECEIVE, 1, 3, &command) == 0);
    CHECK(command == 0x0823);
    CHECK(Command_Word_MCH(1, TRANSMIT, 1, 3, &command) == 0);
    CHECK(command == 0x0C23);
    CHECK(Command_Word_MCH(30, TRANSMIT, 31, 32, &command) == 0);
    CHECK((command & 0x001F) == 0);
    CHECK(Command_Word_MCH(32, TRANSMIT, 1, 3, &command) == einval);

    usint control = 0;
    CHECK(Control_Word_MCH(SENDMSG, 0, CW_BUS_A, CW_NOT_RT2RT, 0, &control) == 0);
    CHECK(control == 0x4200);
    CHECK(Control_Word_MCH(GOTO_MSG, 0, CW_BUS_A, CW_NOT_RT2RT, 0, &control) == 0);
    CHECK(control == 0x2200);
    CHECK(Control_Word_MCH(INVALID_OPCODE_MASK, 0, CW_BUS_A, CW_NOT_RT2RT, 0, &control) ==
          einval);
}

void test_rt_api() {
    CHECK(Init_Module_MCH(SIMULATE, 0) == 0);
    CHECK(Init_Module_MCH(SIMULATE, 0) == eboardtoomany);
    CHECK(Set_Mode_MCH(0, RT_MODE_MCH) == 0);
    CHECK(Set_Protocol_MCH(0, MIL_STD_1553B) == 0);
    CHECK(Set_RT_Num_MCH(0, 2) == 0);
    CHECK(Set_RT_Num_MCH(0, 32) == einval);

    mil1553::Array<usint, 32> data;
    for (size_t i = 0; i < data.size(); ++i) {
        data[i] = static_cast<usint>(0x1000U + i);
    }
    CHECK(Load_Datablk_MCH(0, 1, 0, data.data()) == 0);
    CHECK(Load_Datablk_MCH(0, 0, 0, data.data()) == einval);

    mil1553::Array<usint, 34> readback;
    CHECK(Read_Datablk_MCH(0, 1, 0, readback.data(), STANDARD_CMD, TRANSMIT) == 0);
    CHECK(readback[2] == 0x1000);
    CHECK(readback[33] == 0x101F);

    CHECK(Set_RT_Status_MCH(0, 0x030F) == 0);
    CHECK(Set_Status_Clear_MCH(0, STATIC) == 0);
    usint accessed = 1;
    CHECK(Get_Datablk_Accessed_MCH(0, 1, TRANSMIT, STANDARD_CMD, &accessed) == 0);
    CHECK(accessed == 0);

    CHECK(Set_Mode_MCH(0, BC_MODE_MCH) == 0);
    CHECK(Load_Datablk_MCH(0, 1, 0, data.data()) == emode);
    CHECK(Release_Module_MCH(0) == 0);
    CHECK(Release_Module_MCH(0) == ebadhandle);
}

void test_bc_api() {
    CHECK(Init_Module_MCH(SIMULATE, 0) == 0);
    CHECK(Set_Mode_MCH(0, BC_MODE_MCH) == 0);
    CHECK(Set_Protocol_MCH(0, MIL_STD_1553B) == 0);

    CMDENTRY entry;
    memset(&entry, 0, sizeof(entry));
    entry.control = SENDMSG | CW_BUS_A;
    entry.command1 = 0x0C23;
    entry.datablk = 1;
    CHECK(Set_BC_Cmd_MCH(0, 0, &entry) == 0);
    CMDENTRY readback;
    memset(&readback, 0, sizeof(readback));
    CHECK(Get_BC_Cmd_MCH(0, 0, &readback) == 0);
    CHECK(readback.control == entry.control);
    CHECK(readback.command1 == entry.command1);
    CHECK(readback.datablk == entry.datablk);

    entry.control = GOTO_MSG;
    entry.gotocmd = 0;
    CHECK(Set_BC_Cmd_MCH(0, 1, &entry) == 0);

    usint words[3] = {0xAAAA, 0xBBBB, 0xCCCC};
    CHECK(Load_BC_Datablk_MCH(0, 1, 3, words) == 0);
    usint read_words[3] = {0};
    CHECK(Read_BC_Datablk_MCH(0, 1, 3, read_words) == 0);
    CHECK(read_words[0] == 0xAAAA);
    CHECK(read_words[2] == 0xCCCC);

    usint last = 99;
    CHECK(Last_BC_Cmdnum_MCH(0, &last) == 0);
    CHECK(last == 0);

    CHECK(Set_Mode_MCH(0, RT_MODE_MCH) == 0);
    CHECK(Read_BC_Datablk_MCH(0, 1, 3, read_words) == emode);
    CHECK(Release_Module_MCH(0) == 0);
}

} // namespace

int main() {
    test_command_helpers();
    test_rt_api();
    test_bc_api();

    if (failures != 0) {
        std::cerr << failures << " MCH test check(s) failed\n";
        return 1;
    }
    std::cout << "all MCH API tests passed\n";
    return 0;
}
