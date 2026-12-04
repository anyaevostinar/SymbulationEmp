#include "../../test_utils.h"

#include "../../../default_mode/SymWorld.h"
#include "../../../default_mode/WorldSetup.cc"
#include "../../../default_mode/DataNodes.h"
#include "../../../sgp_mode/SGPWorld.h"
#include "../../../sgp_mode/SGPWorld.cc"
#include "../../../sgp_mode/SGPWorldSetup.cc"
#include "../../../sgp_mode/SGPWorldData.cc"
#include "../../../sgp_mode/SGPW_InteractionMechanismSetup.cc"
#include "../../../sgp_mode/SGPW_TaskProfileSetup.cc"
#include "../../../sgp_mode/ProgramBuilder.h"

#include "../../../catch/catch.hpp"

TEST_CASE("Stress event", "[sgp]") {
  using world_t = sgpmode::SGPWorld;

  sgpmode::SymConfigSGP config;
  config.CYCLES_PER_UPDATE(4);

  config.HOST_REPRO_RES(1000); // No repro for these tests
  config.SYM_HORIZ_TRANS_RES(1000);
  config.SYM_VERT_TRANS_RES(1000);
  config.SEED(61);
  config.TASK_ENV_CFG_PATH("source/test/sgp_mode_test/hardware-test-env.json");
  config.EVENTS_CFG_PATH("source/test/sgp_mode_test/no-events.json");
  config.FILE_PATH("SGPStressMode_test_output");
  test_utils::SetWellMixed(config, 100, 100);
  config.TASK_IO_BANK_SIZE(10);
  config.TASK_IO_UNIQUE_OUTPUT(true);
  // Zero out mutation rates
  test_utils::SetNoMutation(config);
  // Stress settings
  config.ENABLE_STRESS(true);
  config.STRESS_INTERVAL(10);
  config.PARASITE_DEATH_CHANCE(0.75);
  config.MUTUALIST_DEATH_CHANCE(0.25);
  config.BASE_DEATH_CHANCE(0.5);
  // Initialize random number generator
  emp::Random random(config.SEED());
  const size_t world_size = config.INIT_POP_SIZE();

  WHEN("Stress symbionts are mutualists") {
    config.STRESS_TYPE("mutualist");
    config.START_MOI(1);
    world_t world(random, &config);
    world.Setup();
    // Run world up until stress event
    for (size_t i = 0; i < config.STRESS_INTERVAL(); ++i) {
      world.Update();
    }
    // Everyone should be alive, world should be same size as when started
    REQUIRE(world.GetNumOrgs() == world_size);
    // Next update should trigger stress event
    world.Update();
    THEN("Hosts are less likely to die during the stress event") {
      REQUIRE(world.GetNumOrgs() < (world_size * (1 - config.MUTUALIST_DEATH_CHANCE())) + 15);
      REQUIRE(world.GetNumOrgs() > (world_size * (1 - config.MUTUALIST_DEATH_CHANCE())) - 15);
    }
  }

  WHEN("Stress symbionts are parasites") {
    config.STRESS_TYPE("parasite");
    config.START_MOI(1);
    world_t world(random, &config);
    world.Setup();
    // Run world up until stress event
    for (size_t i = 0; i < config.STRESS_INTERVAL(); ++i) {
      world.Update();
    }
    // Everyone should be alive, world should be same size as when started
    REQUIRE(world.GetNumOrgs() == world_size);
    // Next update should trigger stress event
    world.Update();
    THEN("Hosts are more likely to die during the stress event") {
      REQUIRE(world.GetNumOrgs() < (world_size * (1 - config.PARASITE_DEATH_CHANCE())) + 15);
      REQUIRE(world.GetNumOrgs() > (world_size * (1 - config.PARASITE_DEATH_CHANCE())) - 15);
    }
  }

  WHEN("Stress symbionts are neutral") {
    config.STRESS_TYPE("neutral");
    config.START_MOI(1);
    world_t world(random, &config);
    world.Setup();
    // Run world up until stress event
    for (size_t i = 0; i < config.STRESS_INTERVAL(); ++i) {
      world.Update();
    }
    // Everyone should be alive, world should be same size as when started
    REQUIRE(world.GetNumOrgs() == world_size);
    // Next update should trigger stress event
    world.Update();
    THEN("Hosts die according to default probability") {
      REQUIRE(world.GetNumOrgs() < (world_size * (1 - config.BASE_DEATH_CHANCE())) + 15);
      REQUIRE(world.GetNumOrgs() > (world_size * (1 - config.BASE_DEATH_CHANCE())) - 15);
    }
  }

  WHEN("Stress symbionts are interaction based") {
    config.STRESS_TYPE("interaction-value");
    config.PARASITE_DEATH_CHANCE(1);
    config.MUTUALIST_DEATH_CHANCE(0);
    config.BASE_DEATH_CHANCE(0.5);
    WHEN("Symbionts have an interaction value of -1"){
      config.START_MOI(1);
      double int_val = -1;
      config.SYM_INT(int_val);
      world_t world(random, &config);
      world.Setup();
      // Run world up until stress event
      for (size_t i = 0; i < config.STRESS_INTERVAL(); ++i) {
        world.Update();
      }
      // Everyone should be alive, world should be same size as when started
      REQUIRE(world.GetNumOrgs() == world_size);
      // Next update should trigger stress event
      world.Update();
      THEN("Hosts die according to interaction value") {
        REQUIRE(world.GetNumOrgs() < (world_size * (1 - config.PARASITE_DEATH_CHANCE())) + 15);
        REQUIRE(world.GetNumOrgs() > (world_size * (1 - config.PARASITE_DEATH_CHANCE())) - 15);
      }
    }

    WHEN("Symbionts have an interaction value of -0.5"){
      config.START_MOI(1);
      double int_val = -0.5;
      config.SYM_INT(int_val);
      world_t world(random, &config);
      world.Setup();
      // Run world up until stress event
      for (size_t i = 0; i < config.STRESS_INTERVAL(); ++i) {
        world.Update();
      }
      // Everyone should be alive, world should be same size as when started
      REQUIRE(world.GetNumOrgs() == world_size);
      // Next update should trigger stress event
      world.Update();
      THEN("Hosts die according to interaction value") {
        REQUIRE(world.GetNumOrgs() < (world_size * (1 - (config.PARASITE_DEATH_CHANCE() * (-1 * int_val) + (config.BASE_DEATH_CHANCE() * (1 - -1* int_val))))) + 15);
        REQUIRE(world.GetNumOrgs() > (world_size * (1 - (config.PARASITE_DEATH_CHANCE() * (-1 * int_val) + (config.BASE_DEATH_CHANCE() * (1 - -1* int_val))))) - 15);
      }
    }

    WHEN("Symbionts have an interaction value of 0"){
      config.START_MOI(1);
      config.PARASITE_NUM_OFFSPRING_ON_STRESS_INTERACTION(0);
      double int_val = 0;
      config.SYM_INT(int_val);
      world_t world(random, &config);
      world.Setup();
      // Run world up until stress event
      for (size_t i = 0; i < config.STRESS_INTERVAL(); ++i) {
        world.Update();
      }
      // Everyone should be alive, world should be same size as when started
      REQUIRE(world.GetNumOrgs() == world_size);
      // Next update should trigger stress event
      world.Update();
      THEN("Hosts die according to default probability") {
        REQUIRE(world.GetNumOrgs() < (world_size * (1 - (config.PARASITE_DEATH_CHANCE() * (-1 * int_val) + (config.BASE_DEATH_CHANCE() * (1 - -1* int_val))))) + 15);
        REQUIRE(world.GetNumOrgs() > (world_size * (1 - (config.PARASITE_DEATH_CHANCE() * (-1 * int_val) + (config.BASE_DEATH_CHANCE() * (1 - -1* int_val))))) - 15);
      }
      
    }

    WHEN("Symbionts have an interaction value of 0.5"){
      config.START_MOI(1);
      
      double int_val = 0.5;
      config.SYM_INT(int_val);
      world_t world(random, &config);
      world.Setup();
      // Run world up until stress event
      for (size_t i = 0; i < config.STRESS_INTERVAL(); ++i) {
        world.Update();
      }
      // Everyone should be alive, world should be same size as when started
      REQUIRE(world.GetNumOrgs() == world_size);
      // Next update should trigger stress event
      world.Update();
      THEN("Hosts die according to interaction value") {
        REQUIRE(world.GetNumOrgs() < (world_size * (1 - (config.MUTUALIST_DEATH_CHANCE() * (int_val) + (config.BASE_DEATH_CHANCE() * (1 - int_val))))) + 15);
        REQUIRE(world.GetNumOrgs() > (world_size * (1 - (config.MUTUALIST_DEATH_CHANCE() * (int_val) + (config.BASE_DEATH_CHANCE() * (1 - int_val))))) - 15);
      }
    }

    WHEN("Symbionts have an interaction value of 1"){
      config.START_MOI(1);

      double int_val = 1;
      config.SYM_INT(int_val);
      world_t world(random, &config);
      world.Setup();
      // Run world up until stress event
      for (size_t i = 0; i < config.STRESS_INTERVAL(); ++i) {
        world.Update();
      }
      // Everyone should be alive, world should be same size as when started
      REQUIRE(world.GetNumOrgs() == world_size);
      // Next update should trigger stress event
      world.Update();
      THEN("Hosts die according to interaction value") {
        REQUIRE(world.GetNumOrgs() < (world_size * (1 - (config.MUTUALIST_DEATH_CHANCE() * (int_val) + (config.BASE_DEATH_CHANCE() * (1 - int_val))))) + 15);
        REQUIRE(world.GetNumOrgs() > (world_size * (1 - (config.MUTUALIST_DEATH_CHANCE() * (int_val) + (config.BASE_DEATH_CHANCE() * (1 - int_val))))) - 15);
      }
    }
  }

  WHEN("There are no stress symbionts in the world") {
    config.STRESS_TYPE("parasite"); // Set to parasite for high contrast with base death chance
    config.START_MOI(0);  // No symbionts on initialization
    world_t world(random, &config);
    world.Setup();
    // Run world up until stress event
    for (size_t i = 0; i < config.STRESS_INTERVAL(); ++i) {
      world.Update();
    }
    // Everyone should be alive, world should be same size as when started
    REQUIRE(world.GetNumOrgs() == world_size);
    // Next update should trigger stress event
    world.Update();
    THEN("Hosts die according to default probability") {
      REQUIRE(world.GetNumOrgs() < (world_size * (1 - config.BASE_DEATH_CHANCE())) + 15);
      REQUIRE(world.GetNumOrgs() > (world_size * (1 - config.BASE_DEATH_CHANCE())) - 15);
    }
  }

}


TEST_CASE("Stress Escape", "[sgp]") {
  using world_t = sgpmode::SGPWorld;

  sgpmode::SymConfigSGP config;
  config.CYCLES_PER_UPDATE(4);

  config.HOST_REPRO_RES(1000); // No repro for these tests
  config.SYM_HORIZ_TRANS_RES(5);
  config.SYM_VERT_TRANS_RES(5);
  config.SEED(61);
  config.TASK_ENV_CFG_PATH("source/test/sgp_mode_test/hardware-test-env.json");
  config.EVENTS_CFG_PATH("source/test/sgp_mode_test/no-events.json");
  config.FILE_PATH("SGPStressMode_test_output");
  test_utils::SetWellMixed(config, 2, 2);
  // Zero out mutation rates
  test_utils::SetNoMutation(config);
  // Stress settings
  config.ENABLE_STRESS(true);
  config.STRESS_INTERVAL(10);
  config.BASE_DEATH_CHANCE(0.0);
  config.INIT_POP_SIZE(0);
  // Initialize random number generator
  emp::Random random(config.SEED());


  config.STRESS_TYPE("parasite");
  config.FIND_NEIGHBOR_HOST_ATTEMPTS(10);
  
  WHEN("Stress Parasites only Escape on Death") {
    
    config.PARASITE_ESCAPEE_TIMING("on-match-host-death");
    config.PARASITE_NUM_OFFSPRING_ON_STRESS_INTERACTION(1);
    config.TASK_PROFILE_COMPATIBILITY_MODE("task-any-match");
    world_t world(random, &config);
    world.Setup();

    emp::Ptr<sgp_host_t> infected_host = emp::NewPtr<sgp_host_t>(&random, &world, &config, world.GetProgramBuilder().CreateNotProgram(100));
    emp::Ptr<sgp_host_t> uninfected_host = emp::NewPtr<sgp_host_t>(&random, &world, &config, world.GetProgramBuilder().CreateNotProgram(100));
    emp::Ptr<sgp_sym_t> symbiont = emp::NewPtr<sgp_sym_t> (&random, &world, &config, world.GetProgramBuilder().CreateNotProgram(100));

    world.AddOrgAt(infected_host, 0);
    world.AddOrgAt(uninfected_host, 1);
    infected_host->AddSymbiont(symbiont);

    infected_host->GetHardware().GetCPUState().MarkTaskPerformed(0);
    symbiont->GetHardware().GetCPUState().MarkTaskPerformed(0);
    uninfected_host->GetHardware().GetCPUState().MarkTaskPerformed(0);
    
    WHEN("Host dies"){
      config.PARASITE_DEATH_CHANCE(1.0);
      // Run world up until stress event
      for (size_t i = 0; i < config.STRESS_INTERVAL(); ++i) {
        world.Update();
      }
      
      REQUIRE(uninfected_host->HasSym() == false);
      // Next update should trigger stress event
      world.Update();

      THEN("Unifected Host becomes infected") {

        REQUIRE(uninfected_host->HasSym() == true);
      }
    }

    WHEN("Host does not die"){
      config.PARASITE_DEATH_CHANCE(0.0);
      // Run world up until stress event
      for (size_t i = 0; i < config.STRESS_INTERVAL(); ++i) {
        world.Update();
      }
      
      REQUIRE(uninfected_host->HasSym() == false);
      // Next update should trigger stress event
      world.Update();

      THEN("Unifected Host does not become infected") {

        REQUIRE(uninfected_host->HasSym() == false);
      }
    }

    
  }

  WHEN("Stress Parasites Escape Irregardless of Host Death") {
    
    config.PARASITE_ESCAPEE_TIMING("on-match");
    config.PARASITE_NUM_OFFSPRING_ON_STRESS_INTERACTION(1);
    config.TASK_PROFILE_COMPATIBILITY_MODE("task-any-match");
    world_t world(random, &config);
    world.Setup();

    emp::Ptr<sgp_host_t> infected_host = emp::NewPtr<sgp_host_t>(&random, &world, &config, world.GetProgramBuilder().CreateNotProgram(100));
    emp::Ptr<sgp_host_t> uninfected_host = emp::NewPtr<sgp_host_t>(&random, &world, &config, world.GetProgramBuilder().CreateNotProgram(100));
    emp::Ptr<sgp_sym_t> symbiont = emp::NewPtr<sgp_sym_t> (&random, &world, &config, world.GetProgramBuilder().CreateNotProgram(100));

    world.AddOrgAt(infected_host, 0);
    world.AddOrgAt(uninfected_host, 1);
    infected_host->AddSymbiont(symbiont);

    infected_host->GetHardware().GetCPUState().MarkTaskPerformed(0);
    symbiont->GetHardware().GetCPUState().MarkTaskPerformed(0);
    uninfected_host->GetHardware().GetCPUState().MarkTaskPerformed(0);
    
    WHEN("Host dies"){
      config.PARASITE_DEATH_CHANCE(1.0);
      // Run world up until stress event
      for (size_t i = 0; i < config.STRESS_INTERVAL(); ++i) {
        world.Update();
      }
      
      REQUIRE(uninfected_host->HasSym() == false);
      // Next update should trigger stress event
      world.Update();

      THEN("Unifected Host becomes infected") {

        REQUIRE(uninfected_host->HasSym() == true);
      }
    }

    WHEN("Host does not die"){
      config.PARASITE_DEATH_CHANCE(0.0);
      // Run world up until stress event
      for (size_t i = 0; i < config.STRESS_INTERVAL(); ++i) {
        world.Update();
      }
      
      REQUIRE(uninfected_host->HasSym() == false);
      // Next update should trigger stress event
      world.Update();

      THEN("Unifected Host becomes infected") {

        REQUIRE(uninfected_host->HasSym() == true);
      }
    }

    
  }


}

TEST_CASE("Stress hosts evolve", "[sgp][sgp-functional]") {
  using world_t = sgpmode::SGPWorld;

  const size_t world_size = 1000;
  sgpmode::SymConfigSGP config;
  config.SEED(983274);
  config.START_MOI(0);
  test_utils::SetWellMixed(config, world_size, world_size);
  config.TASK_IO_BANK_SIZE(100);
  config.HOST_REPRO_RES(20);
  config.BASE_DEATH_CHANCE(0);
  config.TASK_ENV_CFG_PATH("source/test/sgp_mode_test/hardware-test-env.json");
  config.EVENTS_CFG_PATH("source/test/sgp_mode_test/no-events.json");
  config.TASK_PROFILE_COMPATIBILITY_MODE("task-any-match");
  config.TASK_PROFILE_MODE("self-all");
  config.CYCLES_PER_UPDATE(4);
  config.ENABLE_STRESS(1);

  emp::Random random(config.SEED());
  world_t world(random, &config);

  size_t no_mut_NAND_rate = 65000;
  size_t run_updates = 2000;

  WHEN("Mutation size is 0") {
    config.SGP_MUT_PER_BIT_RATE(0);
    config.FILE_PATH("SGPStressMode_hosts_evolve_mut0_test_output");
    world.Setup();
    size_t nand_task_id = world.GetTaskEnv().GetTaskSet().GetID("NAND");
    size_t total_NANDs = 0;
    for (size_t i = 0; i < run_updates; i++) {
      world.Update();
      total_NANDs += world.GetHostTaskSuccesses().at(nand_task_id);
    }
    THEN("Stress hosts do not accrue mutations late in an experiment") {
      REQUIRE(world.GetNumOrgs() == world_size);
      REQUIRE(total_NANDs > no_mut_NAND_rate - (no_mut_NAND_rate * 0.30));
      REQUIRE(total_NANDs < no_mut_NAND_rate + (no_mut_NAND_rate * 0.30));
    }
  }

  WHEN("Mutation size is greater than 0") {
    config.SGP_MUT_PER_BIT_RATE(0.01);
    config.FILE_PATH("SGPStressMode_hosts_evolve_mut01_test_output");
    world.Setup();
    size_t nand_task_id = world.GetTaskEnv().GetTaskSet().GetID("NAND");
    size_t total_NANDs = 0;
    for (size_t i = 0; i < run_updates; i++) {
      world.Update();
      total_NANDs += world.GetHostTaskSuccesses().at(nand_task_id);
    }
    THEN("Stress hosts accrue more mutations late in an experiment") {
      REQUIRE(world.GetNumOrgs() == world_size);
      REQUIRE(total_NANDs > no_mut_NAND_rate);
    }
  }
}

// TODO (future): Evolution test

// TODO interaction value test