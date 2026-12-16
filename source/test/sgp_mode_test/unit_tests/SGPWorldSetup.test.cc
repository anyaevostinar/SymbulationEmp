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
 * This file is dedicated to unit tests for SGPWorldSetup
 */

using world_t = sgpmode::SGPWorld;
using cpu_state_t = sgpmode::CPUState<world_t>;
using hw_spec_t = sgpmode::SGPHardwareSpec<sgpmode::Library, cpu_state_t, world_t>;
using hardware_t = sgpmode::SGPHardware<hw_spec_t>;
using sgp_host_t = sgpmode::SGPHost<hw_spec_t>;
using sgp_sym_t = sgpmode::SGPSymbiont<hw_spec_t>;
using program_t = typename world_t::sgp_prog_t;

// todo: SetupOrgMode test

TEST_CASE("Setup with an empty population", "[sgp]") {
  sgpmode::SymConfigSGP config;
  config.SYM_LIMIT(1);
	test_utils::SetWellMixed(config, 4, 0);
	config.TASK_IO_BANK_SIZE(10);
  config.SEED(234);
  config.TASK_ENV_CFG_PATH("source/test/sgp_mode_test/hardware-test-env.json");
  emp::Random random(config.SEED());
  world_t world(random, &config);

  WHEN("POP_SIZE is 0 and setup is called") {
		config.INIT_POP_SIZE(0);
    world.Setup();

    THEN("The world is sized correctly") {
      REQUIRE(world.GetSize() == 4);
    }
    THEN("The world is empty") {
      REQUIRE(world.GetNumOrgs() == 0);
    }
  }
}

TEST_CASE("SetupHosts adds correct number of hosts", "[sgp][sgp-unit]") {
  sgpmode::SymConfigSGP config;
  config.TASK_ENV_CFG_PATH("source/test/sgp_mode_test/hardware-test-env.json");
	test_utils::SetWellMixed(config, 4, 0);
	config.TASK_IO_BANK_SIZE(10);
  config.SEED(44);
  emp::Random random(config.SEED());
  world_t world(random, &config);

  size_t host_count = 4;

  WHEN("SetupHosts is called (as part of Setup)") {
		config.INIT_POP_SIZE(host_count);
		world.Setup();
    THEN("The correct number of hosts are added") {
      REQUIRE(world.GetSize() == host_count);
      REQUIRE(world.GetNumOrgs() == host_count);
    }
  }
}

TEST_CASE("SetupHosts adds infected hosts correctly", "[sgp][sgp-unit]") {
  sgpmode::SymConfigSGP config;
  config.TASK_ENV_CFG_PATH("source/test/sgp_mode_test/hardware-test-env.json");
	test_utils::SetWellMixed(config, 4);
	config.TASK_IO_BANK_SIZE(10);
  config.SEED(44);
  config.INIT_POP_SIZE(0);
  emp::Random random(config.SEED());
  world_t world(random, &config);

  size_t host_count = 4;

  WHEN("SetupHosts is called (as part of Setup) and START_MOI is 1") {
		config.START_MOI(1);
		config.INIT_POP_SIZE(host_count);
		world.Setup();

    THEN("The correct number of infected hosts are added") {
      for (size_t i = 0; i < host_count; i++) {
          REQUIRE(world.GetOrgPtr(i)->HasSym());
      }
    }
  }
}


TEST_CASE("Setup correctly sets host task profile functions", "[sgp][sgp-unit]") {
	emp::Random random(61);
	sgpmode::SymConfigSGP config;
	test_utils::SetWellMixed(config, 4, 0);
	config.TASK_IO_BANK_SIZE(10);
	config.TASK_ENV_CFG_PATH("source/test/sgp_mode_test/hardware-test-env.json");

	WHEN("TASK_PROFILE_MODE tracks all parent tasks") {
		config.TASK_PROFILE_MODE("parent-all");
		world_t world(random, &config);
		world.Setup();

		emp::Ptr<sgp_host_t> host = emp::NewPtr<sgp_host_t>(&random, &world, &config);

		host->GetHardware().GetCPUState().MarkTaskPerformed(0);
		host->GetHardware().GetCPUState().SetParentTaskPerformed(1);

		THEN("GetHostTaskProfile returns parental tasks completed") {
			REQUIRE(world.GetHostTaskProfile(*host).CountOnes() == 1);
			REQUIRE(world.GetHostTaskProfile(*host).Get(1) == 1);
		}
		host.Delete();
	}

	WHEN("TASK_PROFILE_MODE tracks all self tasks") {
		config.TASK_PROFILE_MODE("self-all");
		world_t world(random, &config);
		world.Setup();

		emp::Ptr<sgp_host_t> host = emp::NewPtr<sgp_host_t>(&random, &world, &config);

		host->GetHardware().GetCPUState().MarkTaskPerformed(0);
		host->GetHardware().GetCPUState().SetParentTaskPerformed(1);

		THEN("GetHostTaskProfile returns self tasks completed") {
			REQUIRE(world.GetHostTaskProfile(*host).CountOnes() == 1);
			REQUIRE(world.GetHostTaskProfile(*host).Get(0) == 1);
		}
		host.Delete();
	}
}

TEST_CASE("Setup correctly sets symbiont task profile functions", "[sgp][sgp-unit]") {
	emp::Random random(61);
	sgpmode::SymConfigSGP config;
	test_utils::SetWellMixed(config, 4, 0);
	config.TASK_IO_BANK_SIZE(10);
	config.TASK_ENV_CFG_PATH("source/test/sgp_mode_test/hardware-test-env.json");

	WHEN("TASK_PROFILE_MODE tracks all parent tasks") {
		config.TASK_PROFILE_MODE("parent-all");
		world_t world(random, &config);
		world.Setup();

		emp::Ptr<sgp_sym_t> symbiont = emp::NewPtr<sgp_sym_t>(&random, &world, &config);

		symbiont->GetHardware().GetCPUState().MarkTaskPerformed(7);
		symbiont->GetHardware().GetCPUState().SetParentTaskPerformed(8);

		THEN("GetSymbiontTaskProfile returns parental tasks completed") {
			REQUIRE(world.GetSymbiontTaskProfile(*symbiont).CountOnes() == 1);
			REQUIRE(world.GetSymbiontTaskProfile(*symbiont).Get(8) == 1);
		}
		symbiont.Delete();
	}

	WHEN("TASK_PROFILE_MODE tracks all self tasks") {
		config.TASK_PROFILE_MODE("self-all");
		world_t world(random, &config);
		world.Setup();

		emp::Ptr<sgp_sym_t> symbiont = emp::NewPtr<sgp_sym_t>(&random, &world, &config);

		symbiont->GetHardware().GetCPUState().MarkTaskPerformed(7);
		symbiont->GetHardware().GetCPUState().SetParentTaskPerformed(8);

		THEN("GetSymbiontTaskProfile returns self tasks completed") {\
			REQUIRE(world.GetSymbiontTaskProfile(*symbiont).CountOnes() == 1);
			REQUIRE(world.GetSymbiontTaskProfile(*symbiont).Get(7) == 1);
		}
		symbiont.Delete();
	}
}

TEST_CASE("Setup correctly sets up interaction compatibility checks", "[sgp][sgp-unit]"){
	emp::Random random(61);
	sgpmode::SymConfigSGP config;
	test_utils::SetWellMixed(config, 1, 0);
	config.TASK_IO_BANK_SIZE(10);
	config.INIT_POP_SIZE(0);
	config.TASK_ENV_CFG_PATH("source/test/sgp_mode_test/hardware-test-env.json");
	config.TASK_PROFILE_MODE("self-all");
	config.TASK_PROFILE_COMPATIBILITY_MODE("task-any-match");
	config.TAG_COMPATIBILITY_MODE("always");
	world_t world(random, &config);
	
	emp::Ptr<sgp_host_t> host = emp::NewPtr<sgp_host_t>(&random, &world, &config);
	emp::Ptr<sgp_sym_t> symbiont = emp::NewPtr<sgp_sym_t>(&random, &world, &config);
	host->GetHardware().GetCPUState().Reset(9);
	symbiont->GetHardware().GetCPUState().Reset(9);
	

	WHEN("INTERACTION_COMPATIBILITY_MODE allows all interactions (\"always\")") {
		config.INTERACTION_COMPATIBILITY_MODE("always");
		world.Setup();

		WHEN("A host and symbiont have mismatching tags and tasks"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(6);
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(7);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("InteractionCompatibilityCheck returns true"){
				REQUIRE(world.InteractionCompatibilityCheck(*host, *symbiont) == true);
			}
		}
	}
	
	WHEN("INTERACTION_COMPATIBILITY_MODE allows interactions based on task match (\"task-match\")") {
		config.INTERACTION_COMPATIBILITY_MODE("task-match");
		world.Setup();

		WHEN("A host and symbiont have mismatching tags and tasks"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(6);
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(7);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("InteractionCompatibilityCheck returns false"){
				REQUIRE(world.InteractionCompatibilityCheck(*host, *symbiont) == false);
			}
		}

		WHEN("A host and symbiont have mismatching tags and matching tasks"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(6);
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(6);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("InteractionCompatibilityCheck returns true"){
				REQUIRE(world.InteractionCompatibilityCheck(*host, *symbiont) == true);
			}
		}

		WHEN("A host and symbiont have matching tags and mismatching tasks"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(6);
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(7);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(true));

			THEN("InteractionCompatibilityCheck returns false"){
				REQUIRE(world.InteractionCompatibilityCheck(*host, *symbiont) == false);
			}
		}
	}

	WHEN("INTERACTION_COMPATIBILITY_MODE allows interactions based on tag match (\"tag-match\")") {
		config.INTERACTION_COMPATIBILITY_MODE("tag-match");
		config.TAG_COMPATIBILITY_MODE("tag-less-or-equal-cutoff");
		config.TAG_MATCHING(1);
		world.Setup();

		WHEN("A host and symbiont have mismatching tags and tasks"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(6);
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(7);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("InteractionCompatibilityCheck returns false"){
				REQUIRE(world.InteractionCompatibilityCheck(*host, *symbiont) == false);
			}
		}

		WHEN("A host and symbiont have mismatching tags and matching tasks"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(6);
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(6);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("InteractionCompatibilityCheck returns false"){
				REQUIRE(world.InteractionCompatibilityCheck(*host, *symbiont) == false);
			}
		}

		WHEN("A host and symbiont have matching tags and mismatching tasks"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(6);
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(7);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(true));

			THEN("InteractionCompatibilityCheck returns true"){
				REQUIRE(world.InteractionCompatibilityCheck(*host, *symbiont) == true);
			}
		}
	}
	

	host.Delete();
	symbiont.Delete();
}

TEST_CASE("Setup correctly sets up tag compatibility checks", "[sgp][sgp-unit]"){
	emp::Random random(61);
	sgpmode::SymConfigSGP config;
	test_utils::SetWellMixed(config, 1, 0);
	config.TAG_MATCHING(1);
	config.TASK_IO_BANK_SIZE(10);
	config.INIT_POP_SIZE(0);
	config.TASK_ENV_CFG_PATH("source/test/sgp_mode_test/hardware-test-env.json");
	world_t world(random, &config);
	
	emp::Ptr<sgp_host_t> host = emp::NewPtr<sgp_host_t>(&random, &world, &config);
	emp::Ptr<sgp_sym_t> symbiont = emp::NewPtr<sgp_sym_t>(&random, &world, &config);

	WHEN("TAG_COMPATIBILITY_MODE allows all matches (\"always\")"){
		config.TAG_COMPATIBILITY_MODE("always");
		world.Setup();

		WHEN("A host and symbiont have matching tags"){
			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(true));

			THEN("TagCompatibilityCheck returns true"){
				REQUIRE(world.TagCompatibilityCheck(*host, *symbiont) == true);
			}
		}

		WHEN("A host and symbiont have mismatching tags"){
			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("TagCompatibilityCheck returns true"){
				REQUIRE(world.TagCompatibilityCheck(*host, *symbiont) == true);
			}
		}
	}

	WHEN("TAG_COMPATIBILITY_MODE allows matches which are less than or equal to the poisson-drawn distance (\"tag-less-or-equal-cutoff\")"){
		config.TAG_COMPATIBILITY_MODE("tag-less-or-equal-cutoff");
		world.Setup();

		WHEN("A host and symbiont have perfectly matching tags and permissiveness is negative"){
			host->SetTagPermissiveness(-1);
			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(true));

			THEN("TagCompatibilityCheck returns true"){
				REQUIRE(world.TagCompatibilityCheck(*host, *symbiont) == true);
			}
		}

		WHEN("A host and symbiont have mismatching tags and permissiveness is high"){
			host->SetTagPermissiveness(10);
			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("TagCompatibilityCheck returns true"){
				REQUIRE(world.TagCompatibilityCheck(*host, *symbiont) == true);
			}
		}

		WHEN("A host and symbiont have mismatching tags and permissiveness is low"){
			host->SetTagPermissiveness(0);
			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("TagCompatibilityCheck returns false"){
				REQUIRE(world.TagCompatibilityCheck(*host, *symbiont) == false);
			}
		}
	}

	WHEN("TAG_COMPATIBILITY_MODE allows matches which are strictly less than the poisson-drawn distance (\"tag-less-cutoff\")"){
		config.TAG_COMPATIBILITY_MODE("tag-less-cutoff");
		world.Setup();

		WHEN("A host and symbiont have perfectly matching tags and permissiveness is negative"){
			host->SetTagPermissiveness(-1);
			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(true));

			THEN("TagCompatibilityCheck returns false"){
				REQUIRE(world.TagCompatibilityCheck(*host, *symbiont) == false);
			}
		}

		WHEN("A host and symbiont have mismatching tags and permissiveness is high"){
			host->SetTagPermissiveness(10);
			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("TagCompatibilityCheck returns true"){
				REQUIRE(world.TagCompatibilityCheck(*host, *symbiont) == true);
			}
		}

		WHEN("A host and symbiont have mismatching tags and permissiveness is low"){
			host->SetTagPermissiveness(0);
			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("TagCompatibilityCheck returns false"){
				REQUIRE(world.TagCompatibilityCheck(*host, *symbiont) == false);
			}
		}
	}

	host.Delete();
	symbiont.Delete();
}

TEST_CASE("Setup correctly sets up vertical transmission compatibility checks", "[sgp][sgp-unit]"){
	emp::Random random(61);
	sgpmode::SymConfigSGP config;
	test_utils::SetWellMixed(config, 1, 0);
	config.TASK_IO_BANK_SIZE(10);
	config.INIT_POP_SIZE(0);
	config.TASK_ENV_CFG_PATH("source/test/sgp_mode_test/hardware-test-env.json");
	config.TASK_PROFILE_MODE("self-all");
	config.TASK_PROFILE_COMPATIBILITY_MODE("task-any-match");
	config.TAG_COMPATIBILITY_MODE("always");
	world_t world(random, &config);
	
	emp::Ptr<sgp_host_t> host = emp::NewPtr<sgp_host_t>(&random, &world, &config);
	emp::Ptr<sgp_host_t> host_offspring = emp::NewPtr<sgp_host_t>(&random, &world, &config);
	emp::Ptr<sgp_sym_t> symbiont = emp::NewPtr<sgp_sym_t>(&random, &world, &config);
	host->GetHardware().GetCPUState().Reset(9);
	symbiont->GetHardware().GetCPUState().Reset(9);

	WHEN("VERTICAL_TRANSMISSION_COMPATIBILITY_MODE allows all interactions (\"always\")") {
		config.VERTICAL_TRANSMISSION_COMPATIBILITY_MODE("always");
		world.Setup();

		WHEN("A host and symbiont have mismatching tags and tasks"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(6);
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(7);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("CheckVertTransCompatibility returns true"){
				REQUIRE(world.CheckVertTransCompatibility(*symbiont, host_offspring, host) == true);
			}
		}
	}
	
	WHEN("VERTICAL_TRANSMISSION_COMPATIBILITY_MODE allows interactions based on task match (\"task-match\")") {
		config.VERTICAL_TRANSMISSION_COMPATIBILITY_MODE("task-match");
		world.Setup();

		WHEN("A host and symbiont have mismatching tags and tasks"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(6);
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(7);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("CheckVertTransCompatibility returns false"){
				REQUIRE(world.CheckVertTransCompatibility(*symbiont, host_offspring, host) == false);
			}
		}

		WHEN("A host and symbiont have mismatching tags and matching tasks"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(6);
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(6);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("CheckVertTransCompatibility returns true"){
				REQUIRE(world.CheckVertTransCompatibility(*symbiont, host_offspring, host) == true);
			}
		}

		WHEN("A host and symbiont have matching tags and mismatching tasks"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(6);
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(7);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(true));

			THEN("CheckVertTransCompatibility returns false"){
				REQUIRE(world.CheckVertTransCompatibility(*symbiont, host_offspring, host) == false);
			}
		}
	}

	WHEN("VERTICAL_TRANSMISSION_COMPATIBILITY_MODE allows interactions based on tag match (\"tag-match\")") {
		config.VERTICAL_TRANSMISSION_COMPATIBILITY_MODE("tag-match");
		config.TAG_COMPATIBILITY_MODE("tag-less-or-equal-cutoff");
		config.TAG_MATCHING(1);
		world.Setup();

		WHEN("A host and symbiont have mismatching tags and tasks"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(6);
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(7);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("CheckVertTransCompatibility returns false"){
				REQUIRE(world.CheckVertTransCompatibility(*symbiont, host_offspring, host) == false);
			}
		}

		WHEN("A host and symbiont have mismatching tags and matching tasks"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(6);
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(6);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("CheckVertTransCompatibility returns false"){
				REQUIRE(world.CheckVertTransCompatibility(*symbiont, host_offspring, host) == false);
			}
		}

		WHEN("A host and symbiont have matching tags and mismatching tasks"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(6);
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(7);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(true));
			
			THEN("CheckVertTransCompatibility returns true"){
				REQUIRE(world.CheckVertTransCompatibility(*symbiont, host_offspring, host) == true);
			}
		}
	}
	
	host.Delete();
	host_offspring.Delete();
	symbiont.Delete();
}

TEST_CASE("Setup correctly sets up horizontal transmission compatibility checks for infecting empty hosts", "[sgp][sgp-unit]"){
	emp::Random random(61);
	sgpmode::SymConfigSGP config;
	test_utils::SetWellMixed(config, 1, 0);
	config.TASK_IO_BANK_SIZE(10);
	config.INIT_POP_SIZE(0);
	config.TASK_ENV_CFG_PATH("source/test/sgp_mode_test/hardware-test-env.json");
	config.TASK_PROFILE_MODE("self-all");
	config.TASK_PROFILE_COMPATIBILITY_MODE("task-any-match");
	config.OUSTING(1);
	config.OUSTING_MODE("task-profile-stronger-or-equal-match");
	config.TAG_MATCHING(1);
	config.TAG_COMPATIBILITY_MODE("tag-less-or-equal-cutoff");
	world_t world(random, &config);

	auto& prog_builder = world.GetProgramBuilder();

	
	emp::Ptr<sgp_host_t> host = emp::NewPtr<sgp_host_t>(&random, &world, &config, prog_builder.CreateReproProgram(100));
	emp::Ptr<sgp_sym_t> symbiont = emp::NewPtr<sgp_sym_t>(&random, &world, &config);
	host->GetHardware().GetCPUState().Reset(9);
	symbiont->GetHardware().GetCPUState().Reset(9);

	host->SetTag(emp::BitSet<TAG_LENGTH>(true));
	symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));
	

	size_t host_task = 6;
	host->GetHardware().GetCPUState().MarkTaskPerformed(host_task);

	WHEN("HORIZONTAL_TRANSMISSION_COMPATIBILITY_MODE allows all incoming horizontal transmissions (\"always\")") {
		config.HORIZONTAL_TRANSMISSION_COMPATIBILITY_MODE("always");
		world.Setup();

		WHEN("A host is neither tag- nor task-matching"){
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task + 1);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("CheckHorizTransCompatibility returns true"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *symbiont) == true);
			}
		}
	}

	WHEN("HORIZONTAL_TRANSMISSION_COMPATIBILITY_MODE allows task-matching incoming horizontal transmissions (\"task-match\")") {
		config.HORIZONTAL_TRANSMISSION_COMPATIBILITY_MODE("task-match");
		world.Setup();

		WHEN("A host and symbiont are not task-matching"){
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task + 1);

			THEN("CheckHorizTransCompatibility returns false"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *symbiont) == false);
			}
		}

		WHEN("A host and symbiont are task-matching"){
			symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task);
			
			THEN("CheckHorizTransCompatibility returns true"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *symbiont) == true);
			}
		}
	}

	WHEN("HORIZONTAL_TRANSMISSION_COMPATIBILITY_MODE allows tag-matching incoming horizontal transmissions (\"tag-match\")") {
		config.HORIZONTAL_TRANSMISSION_COMPATIBILITY_MODE("tag-match");
		world.Setup();

		WHEN("A host and symbiont are not tag-matching"){
			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));

			THEN("CheckHorizTransCompatibility returns false"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *symbiont) == false);
			}
		}

		WHEN("A host and symbiont are tag-matching"){
			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			symbiont->SetTag(emp::BitSet<TAG_LENGTH>(true));
			
			THEN("CheckHorizTransCompatibility returns true"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *symbiont) == true);
			}
		}
	}

	host.Delete();
	symbiont.Delete();
}

TEST_CASE("Setup correctly sets up horizontal transmission compatibility checks for infecting full hosts (ousting check)", "[sgp][sgp-unit]"){
	emp::Random random(61);
	sgpmode::SymConfigSGP config;
	test_utils::SetWellMixed(config, 1, 0);
	config.TASK_IO_BANK_SIZE(10);
	config.INIT_POP_SIZE(0);
	config.TASK_ENV_CFG_PATH("source/test/sgp_mode_test/hardware-test-env.json");
	config.TASK_PROFILE_MODE("self-all");
	config.TASK_PROFILE_COMPATIBILITY_MODE("task-any-match");
	config.TAG_MATCHING(1);
	config.OUSTING(1);
	config.TAG_COMPATIBILITY_MODE("tag-less-cutoff");
	config.HORIZONTAL_TRANSMISSION_COMPATIBILITY_MODE("tag-match");
	world_t world(random, &config);

	emp::Ptr<sgp_host_t> host = emp::NewPtr<sgp_host_t>(&random, &world, &config);
	emp::Ptr<sgp_sym_t> resident_symbiont = emp::NewPtr<sgp_sym_t>(&random, &world, &config);
	emp::Ptr<sgp_sym_t> incoming_symbiont = emp::NewPtr<sgp_sym_t>(&random, &world, &config);
	
	host->GetHardware().GetCPUState().Reset(9);
	resident_symbiont->GetHardware().GetCPUState().Reset(9);
	incoming_symbiont->GetHardware().GetCPUState().Reset(9);
	size_t host_task = 6;
	host->GetHardware().GetCPUState().MarkTaskPerformed(host_task);

	emp::BitSet<TAG_LENGTH> host_tag = emp::BitSet<TAG_LENGTH>(true);
	emp::BitSet<TAG_LENGTH> similar_to_host_tag = emp::BitSet<TAG_LENGTH>("00000000000000001111111111111111");
	emp::BitSet<TAG_LENGTH> most_similar_to_host_tag = emp::BitSet<TAG_LENGTH>("00000000000011111111111111111111");
	emp::BitSet<TAG_LENGTH> mismatching_to_host_tag = emp::BitSet<TAG_LENGTH>(false);
	host->SetTagPermissiveness(0.5);
	host->SetTag(host_tag);
	resident_symbiont->SetTag(similar_to_host_tag);
	incoming_symbiont->SetTag(mismatching_to_host_tag);

	WHEN("OUSTING is never permitted (\"off\")"){
		config.OUSTING_MODE("off");
		world.Setup();
		host->AddSymbiont(resident_symbiont);

		WHEN("A host is infected by a worse tag- and task-matching symbiont"){
			incoming_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task);

			host->SetTag(emp::BitSet<TAG_LENGTH>(true));
			resident_symbiont->SetTag(emp::BitSet<TAG_LENGTH>(false));
			incoming_symbiont->SetTag(emp::BitSet<TAG_LENGTH>(true));

			THEN("CheckHorizTransCompatibility returns false"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == false);
			}
		}
	}

	WHEN("OUSTING is always permitted (\"always\")"){
		config.OUSTING_MODE("always");
		world.Setup();
		host->AddSymbiont(resident_symbiont);

		WHEN("A host is infected by a better tag- and task-matching symbiont"){
			resident_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task);

			THEN("CheckHorizTransCompatibility returns true"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == true);
			}
		}
	}

	WHEN("OUSTING is always permitted if the incoming symbiont is task-matching (\"task-match\")"){
		config.OUSTING_MODE("task-match");
		world.Setup();
		host->AddSymbiont(resident_symbiont);

		WHEN("A host is infected by a better task-matching symbiont and the incoming symbiont does not task-match"){
			resident_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task);

			THEN("CheckHorizTransCompatibility returns false"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == false);
			}
		}
		
		WHEN("A host is infected by a better task-matching symbiont and the incoming symbiont does task-match"){
			resident_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task);
			resident_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task-1);
			host->GetHardware().GetCPUState().MarkTaskPerformed(host_task-1);
			incoming_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task);

			host->AddSymbiont(resident_symbiont);

			THEN("CheckHorizTransCompatibility returns true"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == true);
			}
		}
	}

	WHEN("HORIZONTAL_TRANSMISSION_COMPATIBILITY_MODE allows better or equal task-matching incoming horizontal transmissions (\"task-profile-stronger-or-equal-match\")") {		
		config.OUSTING_MODE("task-profile-stronger-or-equal-match");
		world.Setup();
		host->AddSymbiont(resident_symbiont);

		WHEN("A host is infected with a better task-matching symbiont"){
			host->GetHardware().GetCPUState().MarkTaskPerformed(host_task - 1);
			resident_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task);
			resident_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task - 1);
			incoming_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task);

			THEN("CheckHorizTransCompatibility returns false"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == false);
			}
		}

		WHEN("A host is infected with an equally-good task-matching symbiont"){
			resident_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task);
			incoming_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task);

			THEN("CheckHorizTransCompatibility returns true"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == true);
			}
		}

		WHEN("A host is infected with a worse task-matching symbiont"){
			resident_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task - 1);
			incoming_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task);

			THEN("CheckHorizTransCompatibility returns true"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == true);
			}
		}
	}

	WHEN("HORIZONTAL_TRANSMISSION_COMPATIBILITY_MODE allows strictly better task-matching incoming horizontal transmissions (\"task-profile-strictly-stronger-match\")") {		
		config.OUSTING_MODE("task-profile-strictly-stronger-match");
		world.Setup();
		host->AddSymbiont(resident_symbiont);

		WHEN("A host is infected with an equally-good task-matching symbiont"){
			resident_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task);
			incoming_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task);

			THEN("CheckHorizTransCompatibility returns false"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == false);
			}
		}

		WHEN("A host is infected with a worse task-matching symbiont"){
			resident_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task - 1);
			incoming_symbiont->GetHardware().GetCPUState().MarkTaskPerformed(host_task);

			THEN("CheckHorizTransCompatibility returns true"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == true);
			}
		}
	}

	WHEN("OUSTING is always permitted if the incoming symbiont is tag-matching (\"tag-match\")"){
		config.OUSTING_MODE("tag-match");
		world.Setup();
		host->AddSymbiont(resident_symbiont);

		resident_symbiont->SetTag(most_similar_to_host_tag);
		
		WHEN("A host is infected by a better tag-matching symbiont and the incoming symbiont does not tag-match"){
			incoming_symbiont->SetTag(mismatching_to_host_tag);

			THEN("CheckHorizTransCompatibility returns false"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == false);
			}
		}

		WHEN("A host is infected by a tag-matching symbiont and the incoming symbiont does tag-match"){
			incoming_symbiont->SetTag(similar_to_host_tag);

			THEN("CheckHorizTransCompatibility returns true"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == true);
			}
		}
	}

	WHEN("OUSTING allows better or equal tag-matching incoming horizontal transmissions (\"tag-stronger-or-equal-match\")"){
		config.OUSTING_MODE("tag-stronger-or-equal-match");
		world.Setup();
		host->AddSymbiont(resident_symbiont);
		
		WHEN("A host is infected by a worse tag-matching symbiont"){
			resident_symbiont->SetTag(similar_to_host_tag);
			incoming_symbiont->SetTag(most_similar_to_host_tag);

			THEN("CheckHorizTransCompatibility returns true"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == true);
			}
		}

		WHEN("A host is infected by an equally-good tag-matching symbiont"){
			resident_symbiont->SetTag(similar_to_host_tag);
			incoming_symbiont->SetTag(similar_to_host_tag);

			THEN("CheckHorizTransCompatibility returns true"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == true);
			}
		}

		WHEN("A host is infected by better tag-matching symbiont"){
			resident_symbiont->SetTag(most_similar_to_host_tag);
			incoming_symbiont->SetTag(similar_to_host_tag);

			THEN("CheckHorizTransCompatibility returns false"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == false);
			}
		}
	}

	WHEN("OUSTING allows better or equal tag-matching incoming horizontal transmissions (\"tag-strictly-stronger-match\")"){
		config.OUSTING_MODE("tag-strictly-stronger-match");
		world.Setup();
		host->AddSymbiont(resident_symbiont);
		
		WHEN("A host is infected by a worse tag-matching symbiont"){
			resident_symbiont->SetTag(similar_to_host_tag);
			incoming_symbiont->SetTag(most_similar_to_host_tag);

			THEN("CheckHorizTransCompatibility returns true"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == true);
			}
		}

		WHEN("A host is infected by an equally-good tag-matching symbiont"){
			resident_symbiont->SetTag(similar_to_host_tag);
			incoming_symbiont->SetTag(similar_to_host_tag);

			THEN("CheckHorizTransCompatibility returns false"){
				REQUIRE(world.CheckHorizTransCompatibility(*host, *incoming_symbiont) == false);
			}
		}
	}

	host.Delete();
	incoming_symbiont.Delete();
}
