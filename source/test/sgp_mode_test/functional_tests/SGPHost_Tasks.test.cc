#include "../../test_utils.h"

#include "../../../default_mode/SymWorld.h"
#include "../../../default_mode/WorldSetup.cc"
#include "../../../default_mode/DataNodes.h"
#include "../../../sgp_mode/SGPWorld.h"
#include "../../../sgp_mode/SGPWorld.cc"
#include "../../../sgp_mode/SGPWorldSetup.cc"
#include "../../../sgp_mode/SGPWorldData.cc"
#include "../../../sgp_mode/SGPW_InteractionMechanismSetup.cc"
#include "../../../sgp_mode/SGPW_CompatibilitySetup.cc"
#include "../../../sgp_mode/ProgramBuilder.h"

/**
 * This file is dedicated to interactions between Hosts and Tasks
 */

using world_t = sgpmode::SGPWorld;
using cpu_state_t = sgpmode::CPUState<world_t>;
using hw_spec_t = sgpmode::SGPHardwareSpec<sgpmode::Library, cpu_state_t, world_t>;
using hardware_t = sgpmode::SGPHardware<hw_spec_t>;
using program_t = typename world_t::sgp_prog_t;
using sgp_host_t = sgpmode::SGPHost<hw_spec_t>;

TEST_CASE("Host Task Credit", "[sgp]") {
  emp::Random random(61);
  sgpmode::SymConfigSGP config;
  config.TASK_IO_BANK_SIZE(10);
  test_utils::SetWellMixed(config, 1, 1);
  config.SYM_LIMIT(2);
  config.TASK_ENV_CFG_PATH("source/test/sgp_mode_test/hardware-test-env.json");
  config.EVENTS_CFG_PATH("source/test/sgp_mode_test/no-events.json");

  world_t world(random, &config);
  world.Setup();

  auto& builder = world.GetProgramBuilder();

  emp::Ptr<sgp_host_t> NOT_host = emp::NewPtr<sgp_host_t>(&random, &world, &config, builder.CreateNotProgram(100));
  world.AddOrgAt(NOT_host, 0);
  for (int i = 0; i < 101; i++) {
    world.Update();
  }

  WHEN("Host should have done NOT task") {
    THEN("Host should get credit for completing NOT task") {
      REQUIRE(NOT_host->GetHardware().GetCPUState().GetTaskPerformed(1) == true);
    }
    THEN("Host should not get credit for completing any other tasks") {
        REQUIRE(NOT_host->GetHardware().GetCPUState().GetTaskPerformed(0) == false);
      for (size_t task_id = 2; task_id < world.GetTaskEnv().GetTaskSet().GetSize(); task_id++) {
        REQUIRE(NOT_host->GetHardware().GetCPUState().GetTaskPerformed(task_id) == false);
      }
    }
  }
}