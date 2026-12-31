#include "mil1553/mch_api.hpp"

#include "mil1553/data.hpp"
#include "mil1553/sim_bus.hpp"
#include "mil1553/words.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

namespace {

constexpr size_t kMaxBcCommands = 1024;
constexpr size_t kMaxBcDataBlocks = 751;
constexpr size_t kMaxRtSubaddresses = 32;
constexpr size_t kMaxWords = 32;

std::string env_string(const char* name, const std::string& fallback) {
    const char* value = getenv(name);
    return (value == nullptr || *value == '\0') ? fallback : std::string(value);
}

int env_int(const char* name, int fallback) {
    const char* value = getenv(name);
    if (value == nullptr || *value == '\0') {
        return fallback;
    }
    char* end = nullptr;
    const long parsed = strtol(value, &end, 10);
    if (end == value || *end != '\0') {
        return fallback;
    }
    return static_cast<int>(parsed);
}

} // namespace

namespace mil1553 {

class MchSim : public sim_bus::RtHandler {
public:
    static MchSim& instance() {
        static MchSim module;
        return module;
    }

    int init(usint device_num, usint module_num);
    int release(int handle);

    int set_mode(int handle, short mode);
    int set_protocol(int handle, short mode);
    int stop_card(int handle);
    int get_bit(int handle, usint* value);

    int set_rt_num(int handle, short rtid);
    int load_datablock(int handle, usint subaddress, usint modecode, usint* data);
    int read_datablock(int handle, usint subaddress, usint modecode, usint* data,
                       short msgtype, short txorrx);
    int set_rt_status(int handle, short status);
    int set_status_clear(int handle, short flag);
    int run_rt(int handle);
    int get_datablock_accessed(int handle, unsigned short subaddr, short txorrx,
                               short msgtype, usint* accessed);

    int set_bc_cmd(int handle, usint cmdnum, CMDENTRY* entry);
    int get_bc_cmd(int handle, usint cmdnum, CMDENTRY* entry);
    int load_bc_datablock(int handle, usint blknum, usint wdcnt, usint* data);
    int read_bc_datablock(int handle, usint blknum, usint wdcnt, usint* data, bool navigation = false);
    int run_bc(int handle);
    int last_bc_cmdnum(int handle, usint* cmdnum);

    sim_bus::TransferResponse handle(const sim_bus::TransferRequest& request) {
        sim_bus::TransferResponse response;
        publish_rt_data(request, response);
        return response;
    }

private:
    struct RtSubaddress {
        Array<Word, kMaxWords> tx_data;
        Array<Word, kMaxWords> rx_data;
        Word tx_info;
        Word tx_time;
        Word rx_info;
        Word rx_time;
        bool tx_accessed;
        bool rx_accessed;

        RtSubaddress()
            : tx_info(0), tx_time(0), rx_info(0), rx_time(0), tx_accessed(false),
              rx_accessed(false) {}
    };

    MchSim()
        : initialized_(false),
          mode_(-1),
          protocol_(MIL_STD_1553B),
          rt_address_(-1),
          rt_status_bits_(0),
          immediate_status_(false),
          time_tag_(0),
          loop_delay_ms_(20),
          last_bc_cmd_(0),
          stop_(false) {}

    bool valid_handle(int handle) const {
        return initialized_ && handle == 0;
    }

    void stop_internal();
    void reset_state();
    void rt_loop();
    void bc_loop();
    static void rt_thread_entry(void* argument);
    static void bc_thread_entry(void* argument);
    bool execute_bc_command(usint pc, CMDENTRY& entry);
    void set_entry_error(usint pc, bool error);

    int publish_rt_data(const sim_bus::TransferRequest& request, sim_bus::TransferResponse& response);
    Word build_rt_status(bool message_error) const;

    Mutex api_mutex_;
    Mutex data_mutex_;
    bool initialized_;
    short mode_;
    short protocol_;
    short rt_address_;
    Word rt_status_bits_;
    bool immediate_status_;
    usint time_tag_;
    int loop_delay_ms_;

    Array<CMDENTRY, kMaxBcCommands> bc_commands_;
    Array<Array<Word, kMaxWords>, kMaxBcDataBlocks> bc_blocks_;
    Array<RtSubaddress, kMaxRtSubaddresses> rt_;
    usint last_bc_cmd_;

    sim_bus::BusClient bus_client_;
    Thread thread_;
    AtomicBool stop_;
};

namespace {

// Environment-driven endpoint configuration. The vendor API has no TCP
// endpoint parameter, so simulation-only configuration is kept outside the API.
struct SimBusConfig {
    std::string host;
    U16 port;
};

SimBusConfig load_bus_config() {
    SimBusConfig config;
    config.host = env_string("MIL1553_SIM_BUS_HOST", "127.0.0.1");
    const int port = env_int("MIL1553_SIM_BUS_PORT", 55553);
    config.port = (port > 0 && port <= 65535) ? static_cast<U16>(port) : 55553;
    return config;
}

std::string error_string(int code) {
    switch (code) {
    case 0: return "success";
    case einval: return "illegal value used as input";
    case emode: return "mode specific command called in the wrong mode";
    case enomodule: return "no module present";
    case ebadhandle: return "invalid handle";
    case eboardtoomany: return "too many modules initialized";
    case eopensim: return "simulation bus connection failed";
    case ewrngmodule: return "wrong module";
    case sim_no_mem: return "no memory for simulation";
    case noirqset: return "interrupts are not allocated in simulation";
    default: return "unknown error";
    }
}

} // namespace

void MchSim::reset_state() {
    LockGuard lock(data_mutex_);
    bc_commands_ = Array<CMDENTRY, kMaxBcCommands>();
    bc_blocks_ = Array<Array<Word, kMaxWords>, kMaxBcDataBlocks>();
    rt_ = Array<RtSubaddress, kMaxRtSubaddresses>();
    last_bc_cmd_ = 0;
    rt_status_bits_ = 0;
    immediate_status_ = false;
    time_tag_ = 0;
}

void MchSim::stop_internal() {
    stop_.store(true);
    bus_client_.interrupt();
    if (thread_.joinable()) {
        thread_.join();
    }
    bus_client_.close();
    stop_.store(false);
}

int MchSim::init(usint device_num, usint module_num) {
    (void)device_num;
    (void)module_num;
    LockGuard lock(api_mutex_);
    if (initialized_) {
        return eboardtoomany;
    }
    initialized_ = true;
    mode_ = -1;
    protocol_ = MIL_STD_1553B;
    rt_address_ = -1;
    loop_delay_ms_ = max_value(0, env_int("MIL1553_SIM_BC_LOOP_MS", 20));
    reset_state();
    return 0;
}

int MchSim::release(int handle) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) {
        return ebadhandle;
    }
    stop_internal();
    reset_state();
    initialized_ = false;
    mode_ = -1;
    rt_address_ = -1;
    return 0;
}

int MchSim::set_mode(int handle, short mode) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode != BC_MODE_MCH && mode != RT_MODE_MCH) return emode;
    stop_internal();
    mode_ = mode;
    rt_address_ = -1;
    reset_state();
    return 0;
}

int MchSim::set_protocol(int handle, short mode) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode != MIL_STD_1553A && mode != MIL_STD_1553B) return einval;
    protocol_ = mode;
    return 0;
}

int MchSim::stop_card(int handle) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    stop_internal();
    return 0;
}

int MchSim::get_bit(int handle, usint* value) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (value == nullptr) return einval;
    *value = 0;
    return 0;
}

int MchSim::set_rt_num(int handle, short rtid) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode_ != RT_MODE_MCH) return emode;
    if (rtid < 0 || rtid > 31) return einval;
    rt_address_ = rtid;
    return 0;
}

int MchSim::load_datablock(int handle, usint subaddress, usint modecode, usint* data) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode_ != RT_MODE_MCH) return emode;
    if (subaddress == 0 || subaddress > 31 || modecode > 31) return einval;
    if (data == nullptr) return einval;
    LockGuard data_lock(data_mutex_);
    Array<Word, kMaxWords>& block = rt_[subaddress].tx_data;
    for (size_t i = 0; i < block.size(); ++i) {
        block[i] = data[i];
    }
    return 0;
}

int MchSim::read_datablock(int handle, usint subaddress, usint modecode, usint* data,
                           short msgtype, short txorrx) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode_ != RT_MODE_MCH) return emode;
    if (subaddress == 0 || subaddress > 31 || modecode > 31) return einval;
    if (data == nullptr) return einval;
    if (msgtype != STANDARD_CMD && msgtype != BRDCAST_CMD) return einval;
    if (txorrx != TRANSMIT && txorrx != RECEIVE) return einval;

    LockGuard data_lock(data_mutex_);
    const RtSubaddress& block = rt_[subaddress];
    data[0] = (txorrx == TRANSMIT) ? block.tx_info : block.rx_info;
    data[1] = (txorrx == TRANSMIT) ? block.tx_time : block.rx_time;
    const Array<Word, kMaxWords>& source =
        (txorrx == TRANSMIT) ? block.tx_data : block.rx_data;
    for (size_t i = 0; i < source.size(); ++i) {
        data[2 + i] = source[i];
    }
    return 0;
}

int MchSim::set_rt_status(int handle, short status) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode_ != RT_MODE_MCH) return emode;
    LockGuard data_lock(data_mutex_);
    rt_status_bits_ = static_cast<Word>(status) & 0x7FFFU;
    return 0;
}

int MchSim::set_status_clear(int handle, short flag) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode_ != RT_MODE_MCH) return emode;
    if (flag != IMMEDIATE && flag != STATIC) return einval;
    immediate_status_ = (flag == IMMEDIATE);
    return 0;
}

int MchSim::get_datablock_accessed(int handle, unsigned short subaddr, short txorrx,
                                   short msgtype, usint* accessed) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode_ != RT_MODE_MCH) return emode;
    if (subaddr > 31) return einval;
    if (txorrx != TRANSMIT && txorrx != RECEIVE) return einval;
    if (msgtype != STANDARD_CMD) return einval;
    if (accessed == nullptr) return einval;
    LockGuard data_lock(data_mutex_);
    RtSubaddress& block = rt_[subaddr];
    if (txorrx == TRANSMIT) {
        *accessed = block.tx_accessed ? 1U : 0U;
        block.tx_accessed = false;
    } else {
        *accessed = block.rx_accessed ? 1U : 0U;
        block.rx_accessed = false;
    }
    return 0;
}

Word MchSim::build_rt_status(bool message_error) const {
    mil1553::StatusWord status;
    status.rt_address = static_cast<U8>(rt_address_);
    status.message_error = message_error;
    status.instrumentation = (rt_status_bits_ & 0x0200U) != 0U;
    status.service_request = (rt_status_bits_ & 0x0100U) != 0U;
    status.busy = (rt_status_bits_ & 0x0008U) != 0U;
    status.subsystem_flag = (rt_status_bits_ & 0x0004U) != 0U;
    status.terminal_flag = (rt_status_bits_ & 0x0001U) != 0U;
    return status.encode();
}

int MchSim::publish_rt_data(const sim_bus::TransferRequest& request,
                            sim_bus::TransferResponse& response) {
    LockGuard lock(data_mutex_);
    if (request.subaddress == 0 || request.subaddress > 31 || request.word_count == 0 ||
        request.word_count > kMaxWords) {
        response.status_word = build_rt_status(true);
        response.data.clear();
        return 0;
    }

    RtSubaddress& block = rt_[request.subaddress];
    const Word info = static_cast<Word>((static_cast<Word>(request.word_count) << 11) | 0x0200U);
    response.status_word = build_rt_status(false);

    if (request.transmit) {
        response.data.assign(block.tx_data.begin(),
                             block.tx_data.begin() + static_cast<ptrdiff_t>(request.word_count));
        block.tx_info = info;
        block.tx_time = ++time_tag_;
        block.tx_accessed = true;
    } else {
        if (request.data.size() != request.word_count) {
            response.status_word = build_rt_status(true);
            return 0;
        }
        for (size_t i = 0; i < request.data.size(); ++i) {
            block.rx_data[i] = request.data[i];
        }
        block.rx_info = info;
        block.rx_time = ++time_tag_;
        block.rx_accessed = true;
    }

    if (immediate_status_) {
        rt_status_bits_ = 0;
    }
    return 0;
}

void MchSim::rt_thread_entry(void* argument) {
    static_cast<MchSim*>(argument)->rt_loop();
}

void MchSim::bc_thread_entry(void* argument) {
    static_cast<MchSim*>(argument)->bc_loop();
}

void MchSim::rt_loop() {
    std::string error;
    if (!bus_client_.serve_rt(*this, &stop_, &error)) {
        if (!stop_.load()) {
            std::cerr << "[mch_sim] RT " << rt_address_ << " bus loop ended: " << error << "\n";
        }
    }
}

int MchSim::run_rt(int handle) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode_ != RT_MODE_MCH) return emode;
    if (rt_address_ < 0) return einval;

    if (thread_.joinable()) {
        stop_internal();
    }

    const SimBusConfig config = load_bus_config();
    std::string error;
    if (!bus_client_.connect_register(config.host, config.port, sim_bus::kRoleRt,
                                      static_cast<U8>(rt_address_),
                                      "rt" + toString(rt_address_), &error)) {
        std::cerr << "[mch_sim] RT " << rt_address_ << " registration failed: " << error << "\n";
        return eopensim;
    }

    stop_.store(false);
    if (!thread_.start(&MchSim::rt_thread_entry, this)) {
        bus_client_.close();
        return eopensim;
    }
    return 0;
}

void MchSim::set_entry_error(usint pc, bool error) {
    LockGuard lock(data_mutex_);
    if (pc >= bc_commands_.size()) return;
    if (error) {
        bc_commands_[pc].control |= CW_RT_ERROR;
    } else {
        bc_commands_[pc].control &= static_cast<Word>(~CW_RT_ERROR);
    }
}

bool MchSim::execute_bc_command(usint pc, CMDENTRY& entry) {
    const mil1553::CommandWord command =
        mil1553::CommandWord::decode(entry.command1);
    if (!command.valid() || command.subaddress == 0) {
        std::cerr << "[mch_sim] BC cmd " << pc << " invalid command word " << entry.command1 << "\n";
        set_entry_error(pc, true);
        return false;
    }
    if (entry.datablk >= kMaxBcDataBlocks) {
        std::cerr << "[mch_sim] BC cmd " << pc << " invalid datablk\n";
        set_entry_error(pc, true);
        return false;
    }

    sim_bus::TransferRequest request;
    request.rt_address = command.rt_address;
    request.subaddress = command.subaddress;
    request.transmit = command.transmit;
    request.word_count = command.word_count;
    request.command_word = entry.command1;

    if (!command.transmit) {
        LockGuard lock(data_mutex_);
        request.data.assign(bc_blocks_[entry.datablk].begin(),
                            bc_blocks_[entry.datablk].begin() +
                                static_cast<ptrdiff_t>(command.word_count));
    }

    sim_bus::TransferResponse response;
    std::string error;
    if (!bus_client_.transfer(request, response, &error)) {
        std::cerr << "[mch_sim] BC cmd " << pc << " transfer failed: " << error << "\n";
        set_entry_error(pc, true);
        return false;
    }

    // Publish the response and its validity together, including recovery.
    const bool valid = response.data.size() == (command.transmit ? command.word_count : 0U)
        && (response.status_word >> 11) == command.rt_address
        && (response.status_word & 0x0400U) == 0;
    LockGuard guard(data_mutex_);
    if (pc >= bc_commands_.size()) return false;
    CMDENTRY& completed = bc_commands_[pc];
    completed.status1 = response.status_word;
    completed.status2 = 0;
    if (!valid) {
        completed.control |= CW_RT_ERROR;
        return false;
    }
    for (size_t i = 0; i < response.data.size(); ++i) {
        bc_blocks_[entry.datablk][i] = response.data[i];
    }
    completed.control &= static_cast<Word>(~CW_RT_ERROR);
    return true;
}

void MchSim::bc_loop() {
    usint pc = 0;
    while (!stop_.load()) {
        CMDENTRY entry;
        memset(&entry, 0, sizeof(entry));
        {
            LockGuard lock(data_mutex_);
            if (pc >= bc_commands_.size()) break;
            entry = bc_commands_[pc];
        }

        const Word opcode = static_cast<Word>(entry.control & 0xF000U);
        if (opcode == END_OF_LIST) {
            break;
        }
        if (opcode == GOTO) {
            if (entry.gotocmd >= bc_commands_.size()) {
                std::cerr << "[mch_sim] BC GOTO target out of range\n";
                break;
            }
            last_bc_cmd_ = pc;
            pc = entry.gotocmd;
            if (loop_delay_ms_ > 0) {
                sleep_ms(static_cast<unsigned long>(loop_delay_ms_));
            }
            continue;
        }
        if (opcode == SKIP_WITH_DELAY) {
            const U64 delay_us = static_cast<U64>(entry.timer) / 24U;
            if (delay_us > 0) {
                sleep_ms(static_cast<unsigned long>((delay_us + 999U) / 1000U));
            }
            ++pc;
            continue;
        }
        if (opcode == LOAD_MINOR_FRAME_TIMER) {
            // The exact MFT loop semantics are intentionally deferred to a later
            // hardware-aligned iteration. Accept the entry so schedules built by
            // vendor tools do not stop the loop prematurely.
            ++pc;
            continue;
        }
        if (opcode == SENDMSG || opcode == INTERRUPT_CONTINUE) {
            last_bc_cmd_ = pc;
            execute_bc_command(pc, entry);
            ++pc;
            continue;
        }

        std::cerr << "[mch_sim] BC unsupported opcode 0x" << std::hex << opcode << std::dec
                  << " at cmd " << pc << "\n";
        break;
    }
    {
        LockGuard lock(data_mutex_);
        last_bc_cmd_ = pc;
    }
}

int MchSim::set_bc_cmd(int handle, usint cmdnum, CMDENTRY* entry) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode_ != BC_MODE_MCH) return emode;
    if (entry == nullptr || cmdnum >= kMaxBcCommands) return einval;
    LockGuard data_lock(data_mutex_);
    bc_commands_[cmdnum] = *entry;
    return 0;
}

int MchSim::get_bc_cmd(int handle, usint cmdnum, CMDENTRY* entry) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode_ != BC_MODE_MCH) return emode;
    if (entry == nullptr || cmdnum >= kMaxBcCommands) return einval;
    LockGuard data_lock(data_mutex_);
    *entry = bc_commands_[cmdnum];
    return 0;
}

int MchSim::load_bc_datablock(int handle, usint blknum, usint wdcnt, usint* data) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode_ != BC_MODE_MCH) return emode;
    if (blknum >= kMaxBcDataBlocks || wdcnt > kMaxWords || data == nullptr) return einval;
    LockGuard data_lock(data_mutex_);
    for (size_t i = 0; i < wdcnt; ++i) {
        bc_blocks_[blknum][i] = data[i];
    }
    return 0;
}

int MchSim::read_bc_datablock(int handle, usint blknum, usint wdcnt, usint* data, bool navigation) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode_ != BC_MODE_MCH) return emode;
    if (blknum >= kMaxBcDataBlocks || wdcnt > kMaxWords || data == nullptr) return einval;
    LockGuard data_lock(data_mutex_);
    // Navigation maps command N to block N and RT address N+1.
    if (navigation) {
        if (blknum >= bc_commands_.size()) return einval;
        const CMDENTRY& entry = bc_commands_[blknum];
        if (entry.datablk != blknum || (entry.control & CW_RT_ERROR)
            || (entry.status1 >> 11) != blknum + 1) return einval;
    }
    for (size_t i = 0; i < wdcnt; ++i) {
        data[i] = bc_blocks_[blknum][i];
    }
    return 0;
}

int MchSim::run_bc(int handle) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode_ != BC_MODE_MCH) return emode;

    if (thread_.joinable()) {
        stop_internal();
    }

    const SimBusConfig config = load_bus_config();
    std::string error;
    if (!bus_client_.connect_register(config.host, config.port, sim_bus::kRoleBc, 0, "bc",
                                      &error)) {
        std::cerr << "[mch_sim] BC registration failed: " << error << "\n";
        return eopensim;
    }

    stop_.store(false);
    if (!thread_.start(&MchSim::bc_thread_entry, this)) {
        bus_client_.close();
        return eopensim;
    }
    return 0;
}

int MchSim::last_bc_cmdnum(int handle, usint* cmdnum) {
    LockGuard lock(api_mutex_);
    if (!valid_handle(handle)) return ebadhandle;
    if (mode_ != BC_MODE_MCH) return emode;
    if (cmdnum == nullptr) return einval;
    LockGuard data_lock(data_mutex_);
    *cmdnum = last_bc_cmd_;
    return 0;
}

} // namespace mil1553

using mil1553::MchSim;

extern "C" {

int Init_Module_MCH(usint device_num, usint module_num) {
    return MchSim::instance().init(device_num, module_num);
}

int Release_Module_MCH(int handle) {
    return MchSim::instance().release(handle);
}

int Set_Mode_MCH(int handle, short mode) {
    return MchSim::instance().set_mode(handle, mode);
}

int Set_Protocol_MCH(int handle, short mode) {
    return MchSim::instance().set_protocol(handle, mode);
}

int Stop_Card_MCH(int handle) {
    return MchSim::instance().stop_card(handle);
}

int Get_BIT_Value_MCH(int handle, usint* bitval) {
    return MchSim::instance().get_bit(handle, bitval);
}

int Get_Error_String_MCH(int errcode, int errlen, char* errstring) {
    if (errstring == nullptr || errlen <= 0) return einval;
    const std::string text = mil1553::error_string(errcode);
    const size_t count =
        mil1553::min_value(text.size(), static_cast<size_t>(errlen - 1));
    memcpy(errstring, text.data(), count);
    errstring[count] = '\0';
    return 0;
}

int Set_RT_Num_MCH(int handle, short rtid) {
    return MchSim::instance().set_rt_num(handle, rtid);
}

int Load_Datablk_MCH(int handle, usint subaddress, usint modecode, usint* data) {
    return MchSim::instance().load_datablock(handle, subaddress, modecode, data);
}

int Read_Datablk_MCH(int handle, usint subaddress, usint modecode, usint* data,
                     short msgtype, short txorrx) {
    return MchSim::instance().read_datablock(handle, subaddress, modecode, data, msgtype, txorrx);
}

int Set_RT_Status_MCH(int handle, short status) {
    return MchSim::instance().set_rt_status(handle, status);
}

int Set_Status_Clear_MCH(int handle, short flag) {
    return MchSim::instance().set_status_clear(handle, flag);
}

int Run_RT_MCH(int handle) {
    return MchSim::instance().run_rt(handle);
}

int Set_Interrupt_Mask_MCH(int handle, usint intr) {
    (void)intr;
    // Interrupt delivery is intentionally outside phase 1. The API is present
    // so a vendor demo-style application can still compile and link.
    return (handle == 0) ? 0 : ebadhandle;
}

int Set_Subaddr_Int_MCH(int handle, usint subaddr, short txorrx, short msgtype,
                        short inttype) {
    (void)subaddr;
    (void)txorrx;
    (void)msgtype;
    (void)inttype;
    return (handle == 0) ? 0 : ebadhandle;
}

int Get_Datablk_Accessed_MCH(int handle, unsigned short subaddr, short txorrx,
                             short msgtype, usint* accessed) {
    return MchSim::instance().get_datablock_accessed(handle, subaddr, txorrx, msgtype, accessed);
}

int Wait_For_Interrupt_MCH(int handle, unsigned int timeout) {
    (void)handle;
    (void)timeout;
    return noirqset;
}

int Set_BC_Cmd_MCH(int handle, usint cmdnum, struct CMDENTRY* entry) {
    return MchSim::instance().set_bc_cmd(handle, cmdnum, entry);
}

int Get_BC_Cmd_MCH(int handle, usint cmdnum, struct CMDENTRY* entry) {
    return MchSim::instance().get_bc_cmd(handle, cmdnum, entry);
}

int Load_BC_Datablk_MCH(int handle, usint blknum, usint wdcnt, usint* data) {
    return MchSim::instance().load_bc_datablock(handle, blknum, wdcnt, data);
}

int Read_Nav_Block_Sim(int handle, usint blknum, usint wdcnt, usint* data) {
    return MchSim::instance().read_bc_datablock(handle, blknum, wdcnt, data, true);
}

int Read_BC_Datablk_MCH(int handle, usint blknum, usint wdcnt, usint* data) {
    return MchSim::instance().read_bc_datablock(handle, blknum, wdcnt, data);
}

int Run_BC_MCH(int handle) {
    return MchSim::instance().run_bc(handle);
}

int Last_BC_Cmdnum_MCH(int handle, usint* cmdnum) {
    return MchSim::instance().last_bc_cmdnum(handle, cmdnum);
}

int Command_Word_MCH(int rtnum, int type, int subaddr, int numwords, usint* commandword) {
    if (rtnum < 0 || rtnum > 31) return einval;
    if (type != TRANSMIT && type != RECEIVE) return einval;
    if (subaddr < 0 || subaddr > 31) return einval;
    if (numwords < 0 || numwords > 32) return einval;
    if (commandword == nullptr) return einval;
    const int count = (numwords == 32) ? 0 : numwords;
    const int word = (rtnum << 11) | (type << 10) | (subaddr << 5) | count;
    *commandword = static_cast<usint>(word);
    return 0;
}

int Control_Word_MCH(usint opcode, usint retrynum, usint bus, usint rt2rt_flag,
                     usint ccodes, usint* controlword) {
    if (controlword == nullptr) return einval;
    if ((opcode & INVALID_OPCODE_MASK) != 0U) return einval;
    const usint opcode_nibble = static_cast<usint>(opcode & 0xF000U);
    if (opcode_nibble == RETRY_ON_COND || opcode_nibble == RETRY_ON_COND_BRANCH ||
        opcode_nibble == RETRY_ON_COND_BRANCH_ALL_FAIL) {
        if (retrynum < 1U || retrynum > 4U) return einval;
    } else {
        retrynum = 0U;
    }
    if (bus != CW_BUS_A && bus != CW_BUS_B) return einval;
    if (rt2rt_flag != CW_RT2RT && rt2rt_flag != CW_NOT_RT2RT) return einval;
    if ((ccodes < LOWEST_CCODE && ccodes != 0U) || ccodes > ALL_CCODES) return einval;
    if (retrynum == 4U) retrynum = 0U;
    *controlword = static_cast<usint>(opcode | (retrynum << 10) | bus | rt2rt_flag | ccodes);
    return 0;
}

} // extern "C"
