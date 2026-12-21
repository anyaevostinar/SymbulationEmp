#ifndef SGP_WORLD_SETUP_C
#define SGP_WORLD_SETUP_C

#include "SGPWorld.h"
#include "org_type_info.h"
#include "hardware/SGPHardware.h"
#include "../utils.h"

#include "sgpl/utility/ThreadLocalRandom.hpp"
#include "emp/datastructs/map_utils.hpp"
#include "emp/tools/string_utils.hpp"
#include "emp/math/math.hpp"


// TODO - assert that sym / host has program
namespace sgpmode {

void SGPWorld::Setup() {
  // Clear all world signals
  ClearWorldSignals();
  // Clear any config snapshot entries
  config_snapshot_entries.clear();

  // Configure population's spatial connectivity
  SetupSpatialStructure();
  // NOTE - Some of this code is repeated from base class.
  //  - Could do some reorganization to copy-paste. E.g., make functions for this,
  //     add hooks into the base setup to give more 1wnstream flexibility.
  const double start_moi = sgp_config.START_MOI();
  // NOTE - should POP_SIZE be changed to INIT_POP_SIZE for clarity?
  long unsigned int POP_SIZE;
  // TODO - add pop mode?
  // NOTE - SetupSpatialStructure should configure pop vector size to be carrying capacity.
  max_world_size = GetSize();
  if (sgp_config.INIT_POP_SIZE() < 0) {
    POP_SIZE = max_world_size;
  } else {
    POP_SIZE = sgp_config.INIT_POP_SIZE();
  }

  // Reset the seed of the main sgp thread based on the config
  // TODO - should this be here? (used to be inside scheduler)
  sgpl::tlrand.Get().ResetSeed(sgp_config.SEED());

  // Configure start tag
  // TODO - clean up start tag management.
  START_TAG.SetUInt64(0, std::numeric_limits<uint64_t>::max());

  // TODO - configure program builder if necessary
  prog_builder.SetStartTag(START_TAG);

  // TODO - print out mapper after all deletes, hand-check
  // TODO - add tests for rectifier inst removals

  // Configure SGP organism type variables based on config settings
  SetupOrgTypeVariables();

  // Remove and rectify instruction set as needed
  DisableConfigurableInstructions();

  // Configure task environment
  SetupTaskEnvironment();

  // Setup mutation operator
  SetupMutator();

  // Setup scheduler
  SetupScheduler();

  // Setup host and symbiont reproduction
  SetupReproduction();

  // Setup any host-symbiont interactions
  SetupHostSymInteractions();

  // Load events
  SetupEvents();

  // Setup task discovery tracking
  SetupTaskDiscoveryTracker();

  // CureHost signal
  // TODO: move to default? Figure out how to remove duplication
  if (sgp_config.CURE()) {
    begin_update_sig.AddAction(
      [this]() {
        if (GetUpdate() == sgp_config.CURE_UPDATES()) {
          CureHosts();
        }
      }
    );
  }

  SetupHosts(&POP_SIZE);
  // NOTE - any way to clean this up a little? Or, add some explanatory comments.
  long unsigned int total_syms = POP_SIZE * start_moi;
  SetupSymbionts(&total_syms);

  CreateDataFiles();
  SnapshotConfig();
  setup = true;
}

void SGPWorld::DisableConfigurableInstructions() {

  // Knock out any mode-related instructions that shouldn't be active for this run
  if (!sgp_config.DONATION_STEAL_INST()) {
    // Knockout donate instruction
    del_inst(
      opcode_rectifier.mapper.begin(),
      opcode_rectifier.mapper.end(),
      Library::GetOpCode("Donate"),
      Library::GetSize()
    );
    // Knockout steal instruction
    del_inst(
      opcode_rectifier.mapper.begin(),
      opcode_rectifier.mapper.end(),
      Library::GetOpCode("Steal"),
      Library::GetSize()
    );
  }

  // If free-living symbionts are disabled, disable the infect instruction
  if (!sgp_config.FREE_LIVING_SYMS()) {
    // Knockout the infect instruction
    del_inst(
      opcode_rectifier.mapper.begin(),
      opcode_rectifier.mapper.end(),
      Library::GetOpCode("Infect"),
      Library::GetSize()
    );
  }

  // if temporally changing environment are off, or if organisms aren't allowed to sense their environment,
  // disable the SenseTask instruction
  if (!sgp_config.INCLUDE_INSTRUCTION_SenseTask()) {
    del_inst(
      opcode_rectifier.mapper.begin(),
      opcode_rectifier.mapper.end(),
      Library::GetOpCode("SenseTask"),
      Library::GetSize()
    );
  }
}

void SGPWorld::SetupScheduler() {
  // Configure scheduler w/max world size (updated in SGPWorld::Setup, and cfg thread count)
  scheduler.SetupScheduler(max_world_size);
  // Scheduler calls world's ProcessOrgAt function
}

void SGPWorld::SetupReproduction() {
  // Setup reproduction queue
  repro_queue.Clear();

  // NOTE - could configure reproduce function in repro queue for maximum
  //        runtime configurability
  repro_queue.SetReproduceOrgFun([this](ReproEvent& repro_info) {
    emp::Ptr<Organism> org = repro_info.org;
    emp::Ptr<Organism> child = org->Reproduce();
    if (child->IsHost()) {
      HostDoBirth(child, org, repro_info.pos);

    } else {
      const emp::WorldPosition sym_offspring_pos = SymDoBirth(child, org, repro_info.pos);
      emp::Ptr<sgp_sym_t> sym_parent = static_cast<sgp_sym_t*>(org.Raw());
      // Trigger any post-birth actions
      after_sym_do_birth_sig.Trigger(sym_offspring_pos, sym_parent);
    }
  });

  // OnBeforePlacement happens during emp::World's AddOrgAt
  // Set CPUState's location when organism is added to the world.
  OnBeforePlacement(
    [this](Organism& org, size_t loc) {
      if (org.IsHost()) {
        static_cast<sgp_host_t&>(org).GetHardware().GetCPUState().SetLocation({loc});
        this->AssignNewEnvIO(static_cast<sgp_host_t&>(org).GetHardware().GetCPUState()); // AEV Question: is there a better place for this?
      } else {
        static_cast<sgp_sym_t&>(org).GetHardware().GetCPUState().SetLocation({loc});
        this->AssignNewEnvIO(static_cast<sgp_sym_t&>(org).GetHardware().GetCPUState());
      }
    }
  );

  SetupHostReproduction();
  SetupSymReproduction();
}

// Configure HostDoBirth signals
void SGPWorld::SetupHostReproduction() {
  // TODO - anything else to configure here?
}

// Configure symbiont reproduction signals
void SGPWorld::SetupSymReproduction() {

  // Configure sym do birth function, if free-living, symbiont offspring go right into world
  if (sgp_config.FREE_LIVING_SYMS()) {
    // Configure sym birth in free-living symbiont mode
    fun_sym_do_birth = [this](
      emp::Ptr<sgp_sym_t> sym_offspring_ptr,
      emp::Ptr<sgp_sym_t> sym_parent_ptr,
      const emp::WorldPosition& parent_pos
    ) -> emp::WorldPosition {
      return FreeLivingSymDoBirth(sym_offspring_ptr, parent_pos);
    };
  } else if (sgp_config.HORIZ_TRANS()){
    // Configure sym birth in non-free-living symbiont mode.
    fun_sym_do_birth = [this](
      emp::Ptr<sgp_sym_t> sym_offspring_ptr,
      emp::Ptr<sgp_sym_t> sym_parent_ptr,
      const emp::WorldPosition& parent_pos
    ) -> emp::WorldPosition {
      return SymAttemptHorizontalInfection(sym_offspring_ptr, sym_parent_ptr, parent_pos);
    };
  } else {
    // Neither horizontal transmission nor free-living symbionts, so fun_sym_do_birth should just return invalid position and clean up the offspring
    fun_sym_do_birth = [this](
      emp::Ptr<sgp_sym_t> sym_offspring_ptr,
      emp::Ptr<sgp_sym_t> sym_parent_ptr,
      const emp::WorldPosition& parent_pos
    ) -> emp::WorldPosition {
      SendToGraveyard(sym_offspring_ptr);
      return emp::WorldPosition();
    };
  }

  // Configure after sym birth data tracking
  // NOTE - Should this be adjusted at all to account for configuration differences?
  // QUESTION - Should this fire for free-living symbionts?
  //            Can instead make this trigger after horizontal transmission
  after_sym_do_birth_sig.AddAction(
    [this](const emp::WorldPosition& sym_baby_pos, emp::Ptr<sgp_sym_t> sym_parent_ptr) {
      sym_parent_ptr->AfterIndependentReproduction(sym_baby_pos);
    }
  );

  // Configure vertical transmission
  // TODO - Probably will need to change VT_TASK_MATCH to a categorical variable
  //        to accommodate different mechanisms for determining whether vt is possible.
  if (sgp_config.VT_TASK_MATCH()) {
    // If task matching required, check.
    fun_vert_trans_compatible = [this](
      sgp_sym_t& sym,
      sgp_host_t& host_offspring,
      sgp_host_t& host_parent
    ) -> bool {
      // Check if host profile and sym profile have any overlap?
      auto& host_profile = fun_get_host_task_profile(host_parent);
      auto& sym_profile = fun_get_sym_task_profile(sym);
      return utils::AnyMatchingOnes(host_profile, sym_profile);
    };
  } else {
    // Otherwise, allow attempt in all cases.
    fun_vert_trans_compatible = [](
      sgp_sym_t& sym,
      sgp_host_t& host_offspring,
      sgp_host_t& host_parent
    ) -> bool {
      return true;
    };
  }

  // TODO - anything else to setup here?
}

// TODO - clear host process signals
void SGPWorld::SetupHosts(long unsigned int* POP_SIZE) {
  // TODO - add any signals for host/endosymbiont initialization?

  // TODO - discuss implications of timing for core launch
  // Launch core if none running.
  before_host_cpu_exec_sig.AddAction(
    [this](sgp_host_t& host) {
      // NOTE - currently, LaunchCPU will only launch if no cores currently running

      host.GetHardware().LaunchCPU(START_TAG);
    }
  );

  // TODO - inject initial population at fixed positions (unless configured otherwise)
  size_t nand_task_id = task_env.GetTaskSet().GetSize();
  if (task_env.GetTaskSet().HasTask("NAND")) {
    nand_task_id = task_env.GetTaskSet().GetID("NAND");
  } else if (task_env.GetTaskSet().HasTask("nand")) {
    nand_task_id = task_env.GetTaskSet().GetID("nand");
  }

  // Going to use the scheduler to fill world up to init pop size.
  scheduler.UpdateSchedule(); // Shuffles schedule

  const size_t init_pop_size = *POP_SIZE;
  emp_assert(init_pop_size <= scheduler.GetScheduleSize());
  const bool host_prog_file_exists = std::filesystem::exists(sgp_config.HOST_PROGRAM_PATH());
  if (!host_prog_file_exists) {
    if(sgp_config["HOST_PROGRAM_PATH"]->GetDefault() == sgp_config["HOST_PROGRAM_PATH"]->GetLiteralValue()){

      std::filesystem::path prog_path(sgp_config.HOST_PROGRAM_PATH());
      if(std::filesystem::is_directory(prog_path.parent_path())){
        std::cout << "Default Host program file does not exist: " << sgp_config.HOST_PROGRAM_PATH() << std::endl;
        std::cout << "Generating now... "  << std::endl;
        GenerateDefaultProgram(true);
        std::cout << "Run ./symbulation_sgp again to use new Host program" << std::endl;
        std::cout << "Exiting.." << std::endl;
      }
      else{
        std::cout << "Default Host program file does not exist: " << sgp_config.HOST_PROGRAM_PATH() << std::endl;
        std::cout << "Directory of Default Host program does not exist..." << std::endl;
        std::cout << "Please add directory and program or change path for Host program"  << std::endl;
        std::cout << "Exiting.."  << std::endl;
      }
    }
    else{
    std::cout << "Host program file does not exist: " << sgp_config.HOST_PROGRAM_PATH() << std::endl;
    }

    std::exit(EXIT_FAILURE);
  }
  for (size_t i = 0; i < init_pop_size; ++i) {
    emp::Ptr<sgp_host_t> new_host;
    sgp_prog_t init_prog(
      prog_builder.LoadProgramFile(sgp_config.HOST_PROGRAM_PATH())
      //prog_builder.CreateNandProgram(PROGRAM_LENGTH)
    );
    switch (sgp_org_type) {
      case org_mode_t::DEFAULT:
        new_host = emp::NewPtr<sgp_host_t>(
          random_ptr,
          this,
          &sgp_config,
          init_prog,
          sgp_config.HOST_INT()
        );
        break;
        // TODO - add back more modes
      default:
        // org mode has already been verified, so something has gone very wrong
        // with that if we're here.
        std::cout << "Unrecognized SGP organism type: " << sgp_config.INTERACTION_MECHANISM() << std::endl;
        break;
    }



    // NOTE - what about other Start MOI values?
    // - these endosymbionts have empty programs?
    if (sgp_config.START_MOI() == 1) {
      const bool sym_prog_file_exists = std::filesystem::exists(sgp_config.SYM_PROGRAM_PATH());
      if (!sym_prog_file_exists) {
        if(sgp_config["SYM_PROGRAM_PATH"]->GetDefault() == sgp_config["SYM_PROGRAM_PATH"]->GetLiteralValue()){
          
           std::filesystem::path prog_path(sgp_config.SYM_PROGRAM_PATH());
          if(std::filesystem::is_directory(prog_path.parent_path())){
            std::cout << "Default Symbiont program file does not exist: " << sgp_config.SYM_PROGRAM_PATH() << std::endl;
            std::cout << "Generating now... "  << std::endl;
            GenerateDefaultProgram(false);
            std::cout << "Run ./symbulation_sgp again to use new Symbiont program" << std::endl;
            std::cout << "Exiting.." << std::endl;
          }
          else{
            std::cout << "Default Symbiont program file does not exist: " << sgp_config.SYM_PROGRAM_PATH() << std::endl;
            std::cout << "Directory of Default Symbiont program does not exist..." << std::endl;
            std::cout << "Please add directory and program or change path for Symbiont program"  << std::endl;
            std::cout << "Exiting.."  << std::endl;
          }
    
        }
        else{
        std::cout << "Symbiont program file does not exist: " << sgp_config.SYM_PROGRAM_PATH() << std::endl;
        }
        std::exit(EXIT_FAILURE);
      }
      sgp_prog_t sym_prog(
        prog_builder.LoadProgramFile(sgp_config.SYM_PROGRAM_PATH())
        //prog_builder.CreateNandProgram(PROGRAM_LENGTH)
      );
      emp::Ptr<sgp_sym_t> new_sym = emp::NewPtr<sgp_sym_t>(
        random_ptr,
        this,
        &sgp_config,
        sym_prog,
        sgp_config.SYM_INT()
      );
      // TODO - add InjectSymIntoHost to wrap
      // NOTE - Move env io assignment to different signal that is triggered on inject?
      // AssignNewEnvIO(new_sym->GetHardware().GetCPUState()); // Add to AddSymbiont
      // Set sym's parent task

      //Try turning off
      if (task_env.IsSymTask(nand_task_id)) {
        new_sym->GetHardware().GetCPUState().SetParentTaskPerformed(nand_task_id, true);
        new_sym->GetHardware().GetCPUState().SetParentFirstTaskPerformed(nand_task_id, true);
      }
      // NOTE - Do we need to set location in cpu state here?
      new_host->AddSymbiont(new_sym);
    }
    // TODO - Add SGPWorld function to wrap inject host function
    // AssignNewEnvIO(new_host->GetHardware().GetCPUState()); // This is in OnPlacement now, so should be fine
    if (task_env.IsHostTask(nand_task_id)) {
      new_host->GetHardware().GetCPUState().SetParentTaskPerformed(nand_task_id, true);
      new_host->GetHardware().GetCPUState().SetParentFirstTaskPerformed(nand_task_id, true);
    }
    // Needs to be add org at instead of inject because we've already resized the
    //   world. (inject in well-mixed mode will inject at end of population).
    // Using the scheduler to fill world randomly (without position replacement)
    // Will fill world completely if init pop size = full carrying capacity.
    const size_t pos = scheduler.GetCurSchedule()[i];
    AddOrgAt(new_host, emp::WorldPosition(pos));
  }
}

void SGPWorld::SetupSymbionts(long unsigned int* total_syms) {
  // NOTE - this was empty in original implementation.

  before_endosym_process_sig.AddAction(
    [this](
      const emp::WorldPosition& sym_pos,
      sgp_sym_t& sym,
      sgp_host_t& host
    ) {
      // NOTE - currently, LaunchCPU will
      sym.GetHardware().LaunchCPU(START_TAG);
    }
  );

  before_freeliving_sym_process_sig.AddAction(
    [this](sgp_sym_t& sym) {
      // NOTE - currently, LaunchCPU will
      sym.GetHardware().LaunchCPU(START_TAG);
    }
  );

}

void SGPWorld::SetupTaskEnvironment() {
  // TODO - configure any world <--> environment interactions that need to be
  //        setup prior to run
  const bool env_file_exists = std::filesystem::exists(sgp_config.TASK_ENV_CFG_PATH());
  if (!env_file_exists) {
    if(sgp_config["TASK_ENV_CFG_PATH"]->GetDefault() == sgp_config["TASK_ENV_CFG_PATH"]->GetLiteralValue()){
      std::cout << "Default Task Environment file does not exist: " << sgp_config.TASK_ENV_CFG_PATH() << std::endl;
      std::cout << "Generating now... "  << std::endl;
      GenerateDefaultTaskEnvironment();
      std::cout << "Run ./symbulation_sgp again to use new Task Environment" << std::endl;
      std::cout << "Exiting.." << std::endl;
    }
    else{
      std::cout << "Environment file does not exist: " << sgp_config.TASK_ENV_CFG_PATH() << std::endl;
    }

    std::exit(EXIT_FAILURE);
  }
  task_env.Setup(
    sgp_config.TASK_ENV_CFG_PATH(),
    sgp_config.TASK_IO_BANK_SIZE(),
    sgp_config.TASK_IO_UNIQUE_OUTPUT()
  );

  // Configure organism input buffers / environment id
  // NOTE - now that assigning new env io is in a function, could
  //        hardcode these calls in "ProcessOrg" functions.
  //        If this isn't something we want to configure at runtime, should do that.
  // TODO - Move assign new env to where host_do_birth_sig
  before_host_do_birth_sig.AddAction(
    [this](
      sgp_host_t& host_offspring,
      sgp_host_t& host_parent,
      const emp::WorldPosition&  parent_pos
    ) {
      // auto& offspring_cpu_state = host_offspring.GetHardware().GetCPUState();
      // auto& parent_cpu_state = host_parent.GetHardware().GetCPUState();
      // AssignNewEnvIO(offspring_cpu_state); // This is in OnPlacement now, so should be fine
    }
  );

  before_sym_do_birth_sig.AddAction(
    [this](
      emp::Ptr<sgp_sym_t> sym_baby_ptr,
      const emp::WorldPosition& parent_pos
    ) {
      // AssignNewEnvIO(sym_baby_ptr->GetHardware().GetCPUState()); // This is in AddSymbiont and OnPlacement now, so should be fine
    }
  );

  // Inconsistent between host do birth, sym do birth, vert trans
  // because vert trans doesn't know sym offspring until after
  after_sym_vert_transmission_sig.AddAction(
    [this](
      emp::Ptr<sgp_sym_t> sym_offspring_ptr,
      emp::Ptr<sgp_sym_t> sym_parent_ptr,
      emp::Ptr<sgp_host_t> host_offspring_ptr,
      emp::Ptr<sgp_host_t> host_parent_ptr,
      bool success                        /* vertical transmission success */
    ) {
      if (!success) return;
      emp_assert(sym_offspring_ptr != nullptr);
    }
  );

  // --- Setup task completion/output buffer checks ---
  // NOTE - discuss timing of this check. Currently happens after executing cpu
  //        fully for this update
  // NOTE - discuss whether we want ability to configure this differently for different
  //        kinds of organisms
  // TODO - Move this into Process functions
  after_host_cpu_exec_sig.AddAction(
    [this](sgp_host_t& host) {
      host.ProcessOutputBuffer();
    }
  );

  // E.g., fine for freeliving and endo syms to have same output processing?
  after_freeliving_sym_cpu_exec_sig.AddAction(
    [this](sgp_sym_t& sym) {
      sym.ProcessOutputBuffer();
    }
  );

  after_endosym_cpu_exec_sig.AddAction(
    [this](
      const emp::WorldPosition& sym_pos,
      sgp_sym_t& sym,
      sgp_host_t& host
    ) {
      sym.ProcessOutputBuffer();
    }
  );
}

void SGPWorld::SetupEvents() {
  // If event file doesn't exist, check if user is using default event setting.
  // If so, create an empty events file that can be used, and let the user know, then proceed to use an empty
  // events manager without needing the file.
  const bool event_file_exists = std::filesystem::exists(sgp_config.EVENTS_CFG_PATH());
  if (!event_file_exists) {
    std::cout << "Event file does not exist: " << sgp_config.EVENTS_CFG_PATH() << std::endl;
    std::string default_events_file_name(sgp_config["EVENTS_CFG_PATH"]->GetDefault());
    // Strip off "" around default file name
    emp::remove_chars(default_events_file_name, "\"");
    if (sgp_config.EVENTS_CFG_PATH() == default_events_file_name) {
      // User has default file path configured.
      // Create an empty events file for them, and let them know.
      GenerateEmptyEventsJSON(default_events_file_name);
      std::cout << "Generating default events file: " << default_events_file_name << std::endl;
      std::cout << "Proceeding with no events" << std::endl;
    } else {
      emp_assert(false, "Non-default event file does not exist.");
      std::exit(EXIT_FAILURE);
    }
  } else {
    event_manager.LoadEventsFromJSON(sgp_config.EVENTS_CFG_PATH(), *this);
  }
}

void SGPWorld::SetupMutator() {
  // NOTE - can add more flexibility to mutator
  mutator.SetPerBitMutationRate(sgp_config.SGP_MUT_PER_BIT_RATE());
  // NOTE - could make host mutator a functor that could be configured here
  //        same with endosymbionts / etc
}

void SGPWorld::SetupTaskDiscoveryTracker() {
  // Reset task discovery tracker with correct number of tasks
  task_discovery_tracker.Reset(task_env.GetTaskCount());
  // Configure on_host_task_credit signal
  // NOTE: Is there a way to "unplug" this action once we're done marking discoveries?
  on_host_task_credit.AddAction(
    [this](sgp_host_t& host, size_t task_id) {
      const bool task_discovered = task_discovery_tracker.IsHostTaskDiscovered(task_id);
      const bool parent_offspring_discovered = task_discovery_tracker.IsHostParentOffspringTaskDiscovered(task_id);
      emp_assert(
        !(!task_discovered && parent_offspring_discovered),
        "It should never be the case that a parent-offspring pair discovered a task but the task hasn't been marked as discovered by a single host."
      );
      // Do nothing if this task has already been fully discovered
      if (task_discovered && parent_offspring_discovered) return;
      // If task hasn't been discovered yet, mark it as discovered.
      if (!task_discovered) {
        task_discovery_tracker.MarkHostTaskDiscovery(
          task_id,
          GetUpdate(),
          host.GetLocation().GetIndex()
        );
      }
      // If task hasn't been discovered by a parent-offspring pair, check whether
      //   this host's parent also performed the task. If so, mark it.
      // Note: this conditional needs to be separate from the previous in case
      //       we need to mark both situations at once (e.g., on initialization)
      if (!parent_offspring_discovered) {
        const bool parent_perf = host.GetHardware().GetCPUState().GetParentTaskPerformed(task_id);
        if (parent_perf) {
          task_discovery_tracker.MarkHostParentOffspringTaskDiscovery(
            task_id,
            GetUpdate(),
            host.GetLocation().GetIndex()
          );
        }
      }
    }
  );

  // Configure on_sym_task_credit signal
  on_sym_task_credit.AddAction(
    [this](sgp_sym_t& sym, size_t task_id) {
      const bool task_discovered = task_discovery_tracker.IsSymTaskDiscovered(task_id);
      const bool parent_offspring_discovered = task_discovery_tracker.IsSymParentOffspringTaskDiscovered(task_id);
      emp_assert(
        !(!task_discovered && parent_offspring_discovered),
        "It should never be the case that a parent-offspring pair discovered a task but the task hasn't been marked as discovered by a single symbiont."
      );
      // Do nothing if this task has already been fully discovered
      if (task_discovered && parent_offspring_discovered) return;
      // Get symbiont location in world
      const size_t location = sym.GetLocation().GetPopID(); // <- PopID Should contain sym's position in world (or sym pop if free-living)
      if (!task_discovered) {
        task_discovery_tracker.MarkSymTaskDiscovery(
          task_id,
          GetUpdate(),
          location
        );
      }
      // If task hasn't been discovered by a parent-offspring pair, check whether
      //   this symbiont's parent also performed the task. If so, mark it.
      if (!parent_offspring_discovered) {
        const bool parent_perf = sym.GetHardware().GetCPUState().GetParentTaskPerformed(task_id);
        if (parent_perf) {
          task_discovery_tracker.MarkSymParentOffspringTaskDiscovery(
            task_id,
            GetUpdate(),
            location
          );
        }
      }
    }
  );
}

/**
   * Input: Bool, Whether the missing default program is the host or sym program.
   *
   * Output: None.
   *
   * Purpose: Creates the default genome and then ends the simulation
   */
void SGPWorld::GenerateDefaultProgram(bool is_host){
  std::string path;
  if(is_host){
    path = sgp_config.HOST_PROGRAM_PATH();
  }
  else{
    path = sgp_config.SYM_PROGRAM_PATH();
  }
  prog_builder.SaveProgramFile(prog_builder.CreateNandProgram(PROGRAM_LENGTH), path);
}

/**
   * Input: None
   *
   * Output: None
   *
   * Purpose: Creates the default task environment and then ends the simulation
   */
void SGPWorld::GenerateDefaultTaskEnvironment(){
  std::string path = sgp_config.TASK_ENV_CFG_PATH();

  std::ofstream envFile(path);

  if (!envFile) {
      std::cout << "Error: Could not create new environment file" << std::endl;
      std::exit(EXIT_FAILURE);
  }

  envFile << R"({
  "shared": {
    "tasks": [
      {"name": "NAND", "value": 1, "reward_mode": "add"},
      {"name": "NOT", "value": 1, "reward_mode": "add"},
      {"name": "OR_NOT", "value": 2, "reward_mode": "add"},
      {"name": "AND", "value": 2, "reward_mode": "add"},
      {"name": "OR", "value": 4, "reward_mode": "add"},
      {"name": "AND_NOT", "value": 4, "reward_mode": "add"},
      {"name": "NOR", "value": 8, "reward_mode": "add"},
      {"name": "XOR", "value": 8, "reward_mode": "add"},
      {"name": "EQU", "value": 16, "reward_mode": "add"}
    ]
  }
})";

  envFile.close();

}

}

#endif