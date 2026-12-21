#ifndef SGPHARDWARE_H
#define SGPHARDWARE_H

#include "CPUState.h"
#include "Instructions.h"
#include "GenomeLibrary.h"
#include "../../default_mode/Host.h"

#include "sgpl/algorithm/execute_cpu_n_cycles.hpp"
#include "sgpl/hardware/Cpu.hpp"
#include "sgpl/program/Program.hpp"
#include "sgpl/spec/Spec.hpp"
#include "sgpl/utility/ThreadLocalRandom.hpp"
#include "emp/datastructs/set_utils.hpp"

#include <iostream>
#include <string>

namespace sgpmode {


/**
 * Represents the virtual CPU and the program genome for an organism in the SGP
 * mode.
 * @tparam HW_SPEC_T: Contains the internal hardware of the organism, used as a specifier to allow easy swapping of hardware
 */
template<typename HW_SPEC_T>
class SGPHardware {
public:
  using this_t = SGPHardware<HW_SPEC_T>;
  using spec_t = HW_SPEC_T;
  using cpu_t = sgpl::Cpu<spec_t>;
  using program_t = sgpl::Program<spec_t>;
  using inst_t = sgpl::Instruction<spec_t>;
  using jump_table_t = sgpl::JumpTable<spec_t, typename spec_t::global_matching_t>;
  using world_t = typename spec_t::world_t;
  using cpu_state_t = CPUState<world_t>;
  using tag_t = typename spec_t::tag_t;

protected:
  cpu_t cpu;
  program_t program;
  cpu_state_t state;       // cpu_t Peripheral
  /**
   * Input: The instruction to print, and the context needed to print it.
   *
   * Output: None
   *
   * Purpose: Prints out the human-readable representation of a single
   * instruction.
   */
  void PrintOp(
    const inst_t& ins,
    const emp::map<std::string, size_t>& arities,
    jump_table_t& table,
    std::ostream& out = std::cout
  ) ;

  // Internal helper function for initializing local jump table used by
  // symbulation jump instructions.
  void InitializeLocalJumpTable() {
    // Get global jump table in sgplite cpu
    auto& table = cpu.GetActiveCore().GetGlobalJumpTable();
    auto& state_jump_table = state.GetJumpTable();
    const auto& jump_opcodes = state.GetWorld().GetJumpInstOpcodes();
    // NOTE - jump table was previously size 100. Seemed like that was because
    //        program size is 100?
    state_jump_table.resize(program.size(), 0);
    size_t idx = 0;
    for (auto& inst : program) {
      const uint8_t inst_opcode = inst.op_code;
      if (emp::Has(jump_opcodes, inst_opcode)) {
        const auto entry{table.MatchRegulated(inst.tag)};
        state_jump_table[idx] = (entry.size() > 0) ?
          table.GetVal(entry.front()) :
          idx; // sgpl will advance program counter
      }
      ++idx;
    }
  }

  /**
   * Input: None
   *
   * Output: None
   *
   * Purpose: Initializes the jump table and task information in the CPUState.
   * Should be called when a new CPU is created or the program is changed.
   */
  // TODO - should this be launching cores? At the moment, it needs to.
  void InitializeState() {
    cpu.InitializeAnchors(program);
    LaunchCPU(state.GetWorld().START_TAG);

    // NOTE - this is awkward: it requires that a CPU core be launched to run.
    //        This means that we need the start tag for any operation that would reset the CPU.
    // Initialize local jump table for program.
    InitializeLocalJumpTable();
  }

public:

  /**
   * Constructs a new CPU for an ancestor organism, with a blank genome.
   */
  SGPHardware(
    emp::Ptr<world_t> world_ptr,
    emp::Ptr<Organism> organism
  ) :
    program(),
    state(
      world_ptr,
      organism,
      world_ptr->GetTaskCount()
    )
  {
    // State constructor (above) will reset cpu state.
    // InitializeState (below) will configure the local jump table using program.
    InitializeState();
  }

  /**
   * Constructs a new CPU with a copy of another CPU's genome.
   */
  SGPHardware(
    emp::Ptr<world_t> world_ptr,
    emp::Ptr<Organism> organism,
    const program_t& program
  ) :
    program(program),
    state(
      world_ptr,
      organism,
      world_ptr->GetTaskCount()
    )
  {
    // State constructor (above) will reset cpu state.
    // InitializeState (below) will configure the local jump table using program.
    InitializeState();
  }

  /**
   * Input: None
   *
   * Output: None
   *
   * Purpose: To destruct the objects belonging to CPU.
   */
  ~SGPHardware() { }

  /**
   * Input: None
   *
   * Output: None
   *
   * Purpose: Resets the CPU to its initial state.
   */
  void Reset() {
    Reset(state.GetNumTasks());
  }

  // TODO - is there a reason we might want to support different start tags?
  /**
   * Input: number of tasks
   *
   * Output: None
   *
   * Purpose: Resets the CPU to its initial state, with the new task count.
   */
  void Reset(size_t task_count) {
    // cpu.Reset(); TODO - can get rid of because InitializeState resets cpu
    state.Reset(task_count);
    InitializeState();
  }

  /**
   * Input: pointer to a new program
   *
   * Output: None
   *
   * Purpose: Assigns the hardware a new program and resets the cpu state
   */
  void SetProgram(const program_t& new_program) {
    program = new_program;
    Reset();
  }

  /**
   * Input: the starting tag of the program, whether to launch the tag irregardless of its status
   *
   * Output: None
   *
   * Purpose: Start a CPU core if none have been started
   */
  void LaunchCPU(const tag_t& start_tag, bool force_launch=false) {
    // If CPU has no active cores or force is true, launch a core.
    if (force_launch || !cpu.HasActiveCore()) {
      cpu.DoLaunchCore(start_tag);
    }
  }

  /**
   * Input: The location of the organism (used for reproduction), and the number
   * of CPU cycles to run. If the organism shouldn't be allowed to reproduce,
   * then the location should be `emp::WorldPosition::invalid_id`.
   *
   * Output: None
   *
   * Purpose: Steps the CPU forward a certain number of cycles.
   */
  void RunCPUStep(size_t n_cycles=1) {

    // TODO / NOTE - Why set location on every CPU step?
    // -> Moved into ProcessOrg
    // state.SetLocation(location);
    // std::cout << "RunCPUStep" << std::endl;
    // std::cout << "  - Has active core? " << cpu.HasActiveCore() << std::endl;
    // std::cout << "  - Max cores: " << cpu.GetMaxCores() << std::endl;
    // std::cout << "  - Busy cores: " << cpu.GetNumBusyCores() << std::endl;
    sgpl::execute_cpu_n_cycles<spec_t>(n_cycles, cpu, program, state);
    state.IncCPUCyclesSinceRepro(n_cycles);
    // sgpl::execute_cpu_n_cycles<spec_t>(5, cpu, program, state);
  }

  /**
   * Input: None
   *
   * Output: Returns the CPU's program
   *
   * Purpose: To Get the Program of an Organism from its CPU
   */
  const program_t& GetProgram() const { return program; }
  program_t& GetProgram() { return program; }

  /**
   * Input: None
   *
   * Output: Returns the CPU state
   *
   * Purpose: To Get the CPU state of the organism from its CPU
   */
  const cpu_state_t& GetCPUState() const { return state; }
  cpu_state_t& GetCPUState() { return state; }

   /**
   * Input: None
   *
   * Output: Returns the CPU
   *
   * Purpose: To Get the CPU of the organism
   */
  cpu_t& GetCPU() { return cpu; }
  const cpu_t& GetCPU() const { return cpu; }


  /**
   * Input: id of register
   *
   * Output: Returns the value of the register at reg_id
   *
   * Purpose: To Get the value of the specifed register
   */
  uint32_t GetRegister(size_t reg_id) {
    emp_assert(cpu.HasActiveCore());
    auto& registers = cpu.GetActiveCore().registers;
    return (*reinterpret_cast<uint32_t*>(&registers[reg_id]));
  }

  /**
   * Input: id of register, new value of the register
   *
   * Output: None
   *
   * Purpose: To Set the value of the specifed register to the specified value
   */
  void SetRegister(size_t reg_id, uint32_t value) {
    // uint32_t *a = (uint32_t *)&core.registers[reg_id];
    Reg(reg_id) = value;
  }

  /**
   * Input: vector of values
   *
   * Output: None
   *
   * Purpose: To Set the value of each register to their corresponding value in the vector
   */
  void SetRegisters(const emp::vector<uint32_t>& values) {
    emp_assert(values.size() <=  spec_t::num_registers);
    for (size_t i = 0; i < values.size(); ++i) {
      Reg(i) = values[i];
    }
  }

  /**
   * Input: id of register
   *
   * Output: pointer to the specified register
   *
   * Purpose: To get a reference to a register in order to both access and change its value
   */
  uint32_t& Reg(size_t reg_id) {
    emp_assert(cpu.HasActiveCore());
    auto& registers = cpu.GetActiveCore().registers;
    return reinterpret_cast<uint32_t&>(registers[reg_id]);
  }

  /**
   * Input: None
   *
   * Output: None
   *
   * Purpose: Prints out a human-readable representation of the program code of
   * the organism's genome to the given output stream or standard output.
   */
  // TODO - clean up printing
  void PrintCode(std::ostream& out = std::cout) {
    // TODO - refactor internal/external dependencies of these functions
    //        could also consider shifting this functionality outside of this
    //        class and into a utilities file.
    for (auto i : program) {
      PrintOp(
        i,
        lib_info::arities,
        cpu.GetActiveCore().GetGlobalJumpTable(),
        out
      );
    }
  }

};

// TODO - clean this function up
template<typename HW_SPEC_T>
void SGPHardware<HW_SPEC_T>::PrintOp(
  const sgpl::Instruction<HW_SPEC_T>& ins,
  const emp::map<std::string, size_t>& arities,
  jump_table_t& table,
  std::ostream& out
) {
  const std::string& name = ins.GetOpName();
  if (arities.count(name)) {
    // Simple instruction
    out << "    " << emp::to_lower(name);
    for (size_t i = 0; i < 12 - name.length(); i++) {
      out << ' ';
    }
    size_t arity = arities.at(name);
    bool first = true;
    for (size_t i = 0; i < arity; i++) {
      if (!first) {
        out << ", ";
      }
      first = false;
      out << 'r' << (int)ins.args[i];
    }
  } else {
    // Jump or anchor with a tag
    // Match the tag to the correct global anchor, then print it out as a
    // 2-letter code AA, AB, etc.
    auto match = table.MatchRegulated(ins.tag);
    std::string tag_name;
    if (match.size()) {
      size_t tag = match.front();
      tag_name += 'A' + tag / 26;
      tag_name += 'A' + tag % 26;
    } else {
      tag_name = "<nowhere>";
    }
    
    if (name == "JumpIfNEq" || name == "JumpIfLess" || name == "JumpIfEq") {
      
      out << "    " << emp::to_lower(name);
      for (size_t i = 0; i < 12 - name.length(); i++) {
        out << ' ';
      }
      out << 'r' << (int)ins.args[0] << ", r" << (int)ins.args[1] << ", "
          << tag_name;

    } else if (name == "Global Anchor") {
      out << tag_name << ':';
    } else {
      out << "<unknown " << name << ">";
    }
  }
  out << '\n';
}




}

#endif
