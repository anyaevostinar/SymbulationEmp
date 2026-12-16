#ifndef SGP_TASK_PROFILE_SETUP_CC
#define SGP_TASK_PROFILE_SETUP_CC

#include "SGPWorld.h"


namespace sgpmode {

void SGPWorld::SetupTaskProfileMode() {
  // Setup what we use for host/symbiont task profiles
  // PARENT-ALL
  // PARENT-FIRST
  // SELF-ALL
  // SELF-FIRST
  // TODO - Create an enum!
  if (sgp_config.TASK_PROFILE_MODE() == "parent-all") {
    fun_get_host_task_profile = [](const sgp_host_t& host) -> const emp::BitVector& {
      return host.GetHardware().GetCPUState().GetParentTasksPerformed();
    };
    fun_get_sym_task_profile = [](const sgp_sym_t& sym) -> const emp::BitVector& {
      return sym.GetHardware().GetCPUState().GetParentTasksPerformed();
    };
  } else if (sgp_config.TASK_PROFILE_MODE() == "parent-first") {
    fun_get_host_task_profile = [](const sgp_host_t& host) -> const emp::BitVector& {
      return host.GetHardware().GetCPUState().GetParentFirstTaskPerformed();
    };
    fun_get_sym_task_profile = [](const sgp_sym_t& sym) -> const emp::BitVector& {
      return sym.GetHardware().GetCPUState().GetParentFirstTaskPerformed();
    };
  } else if (sgp_config.TASK_PROFILE_MODE() == "self-all") {
    fun_get_host_task_profile = [](const sgp_host_t& host) -> const emp::BitVector& {
      return host.GetHardware().GetCPUState().GetTasksPerformed();
    };
    fun_get_sym_task_profile = [](const sgp_sym_t& sym) -> const emp::BitVector& {
      return sym.GetHardware().GetCPUState().GetTasksPerformed();
    };
  } else if (sgp_config.TASK_PROFILE_MODE() == "self-first") {
    fun_get_host_task_profile = [](const sgp_host_t& host) -> const emp::BitVector& {
      return host.GetHardware().GetCPUState().GetFirstTaskPerformed();
    };
    fun_get_sym_task_profile = [](const sgp_sym_t& sym) -> const emp::BitVector& {
      return sym.GetHardware().GetCPUState().GetFirstTaskPerformed();
    };
  } else {
    std::cout << "Unrecognized TASK_PROFILE_MODE: " << sgp_config.TASK_PROFILE_MODE() << std::endl;
    std::cout << "Exiting." << std::endl;
    exit(-1);
  }
}

void SGPWorld::SetupTaskProfileCompatibilityMode() {
  // Setup function that determines task profile compatibility
  // Task profile is determined by TASK_PROFILE_MODE
  if (sgp_config.TASK_PROFILE_COMPATIBILITY_MODE() == "always") {
    // Task profiles are always compatible no matter their makeup.
    fun_task_profile_compatibility_check = [this](
      const emp::BitVector& a,
      const emp::BitVector& b
    ) -> bool {
      return true;
    };
  } else if (sgp_config.TASK_PROFILE_COMPATIBILITY_MODE() == "task-any-match") {
    // Task profiles are compatible if they have at least one shared task between them.
    fun_task_profile_compatibility_check = [this](
      const emp::BitVector& a,
      const emp::BitVector& b
    ) -> bool {
      return utils::AnyMatchingOnes(a, b);
    };
  } else if (sgp_config.TASK_PROFILE_COMPATIBILITY_MODE() == "task-perfect-match") {
    fun_task_profile_compatibility_check = [this](
      const emp::BitVector& a,
      const emp::BitVector& b
    ) -> bool {
      return a == b;
    };
  } else {
    std::cout << "Unrecognized TASK_PROFILE_COMPATIBILITY_MODE: " << sgp_config.TASK_PROFILE_COMPATIBILITY_MODE() << std::endl;
    std::cout << "Exiting." << std::endl;
    exit(-1);
  }

}

/***
 * Set up TAG_COMPATIBILITY_MODE. 
 * Determines whether hosts and symbionts tag match
 */
void SGPWorld::SetupTagCompatibilityMode() {
  if (sgp_config.TAG_COMPATIBILITY_MODE() == "always") {
    fun_tag_compatibility_check = [this](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool {
      return true;
    };
  } else if (sgp_config.TAG_COMPATIBILITY_MODE() == "tag-less-or-equal-cutoff") {
    if(sgp_config.TAG_MATCHING() == false) {
      std::cout << "Tag matching must be on for tags to be used!" << std::endl;
      std::cout << "Exiting." << std::endl;
      exit(-1);
    }
    fun_tag_compatibility_check = [this](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool {
      const double tag_distance = (*tag_metric)(host.GetTag(), sym.GetTag()) * TAG_LENGTH;
      const double permissiveness_mean = host.GetTagPermissiveness();
      const double cutoff = GetRandom().GetPoisson(permissiveness_mean * TAG_LENGTH);
      return tag_distance <= cutoff;
    };
  } else if (sgp_config.TAG_COMPATIBILITY_MODE() == "tag-less-cutoff") {
    if(sgp_config.TAG_MATCHING() == false) {
      std::cout << "Tag matching must be on for tags to be used!" << std::endl;
      std::cout << "Exiting." << std::endl;
      exit(-1);
    }
    fun_tag_compatibility_check = [this](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool {
      const double tag_distance = (*tag_metric)(host.GetTag(), sym.GetTag()) * TAG_LENGTH;
      const double permissiveness_mean = host.GetTagPermissiveness();
      const double cutoff = GetRandom().GetPoisson(permissiveness_mean * TAG_LENGTH);
      return tag_distance < cutoff;
    };
  } else {
    std::cout << "Unrecognized TAG_COMPATIBILITY_MODE: " << sgp_config.TAG_COMPATIBILITY_MODE() << std::endl;
    std::cout << "Exiting." << std::endl;
    exit(-1);
  }
}

/***
 * Set up INTERACTION_COMPATIBILITY_MODE. 
 * Determines whether hosts and symbionts can interact
 */
void SGPWorld::SetupInteractionCompatibilityMode() {
  if (sgp_config.INTERACTION_COMPATIBILITY_MODE() == "always") {
    // Interactions can always happen
    fun_interaction_compatibility_check = [this](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool {
      return true;
    };
  } else if (sgp_config.INTERACTION_COMPATIBILITY_MODE() == "task-match") {
    // Interactions are compatible if tasks match
    fun_interaction_compatibility_check = [this](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool {
      return fun_task_profile_compatibility_check(fun_get_host_task_profile(host), fun_get_sym_task_profile(sym));
    };
  } else if (sgp_config.INTERACTION_COMPATIBILITY_MODE() == "tag-match") {
    // Interactions are compatible if tags match
    fun_interaction_compatibility_check = [this](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool {
      return fun_tag_compatibility_check(host, sym);
    };
  } else {
    std::cout << "Unrecognized INTERACTION_COMPATIBILITY_MODE: " << sgp_config.INTERACTION_COMPATIBILITY_MODE() << std::endl;
    std::cout << "Exiting." << std::endl;
    exit(-1);
  }
}

/***
 * Set up VERTICAL_TRANSMISSION_COMPATIBILITY_MODE. 
 * Determines whether a symbiont can vertically transmit
 */
void SGPWorld::SetupVerticalTransmissionCompatibilityMode() {
  // Configure vertical transmission
  if (sgp_config.VERTICAL_TRANSMISSION_COMPATIBILITY_MODE() == "always") {
    // Allow attempt in all cases.
    fun_vert_trans_compatible = [this](
      sgp_sym_t& sym,
      sgp_host_t& host_offspring,
      sgp_host_t& host_parent
    ) -> bool {
      return true;
    };
  } else if (sgp_config.VERTICAL_TRANSMISSION_COMPATIBILITY_MODE() == "task-match") {
    // allow attempt if tasks are matching (defined by TASK_PROFILE_COMPATIBILITY_MODE)
    fun_vert_trans_compatible = [this](
      sgp_sym_t& sym,
      sgp_host_t& host_offspring,
      sgp_host_t& host_parent
    ) -> bool {
      auto& host_profile = fun_get_host_task_profile(host_parent);
      auto& sym_profile = fun_get_sym_task_profile(sym);
      return fun_task_profile_compatibility_check(host_profile, sym_profile);
    };
  } else if (sgp_config.VERTICAL_TRANSMISSION_COMPATIBILITY_MODE() == "tag-match") {
    // allow attempt if tags are matching (defined by TAG_COMPATIBILITY_MODE)
    fun_vert_trans_compatible = [this](
      sgp_sym_t& sym,
      sgp_host_t& host_offspring,
      sgp_host_t& host_parent
    ) -> bool {
      return fun_tag_compatibility_check(host_parent, sym);
    };
  } else{
    std::cout << "Unrecognized VERTICAL_TRANSMISSION_COMPATIBILITY_MODE: " << sgp_config.TAG_COMPATIBILITY_MODE() << std::endl;
    std::cout << "Exiting." << std::endl;
    exit(-1);
  }
}

/***
 * Set up VERTICAL_TRANSMISSION_COMPATIBILITY_MODE. 
 * Determines whether a symbiont can horizontally transmit
 */
void SGPWorld::SetupHorizontalTransmissionCompatibilityMode() {
  
  // Setup base HT compatibility (governs whether symbionts can infect a non-full host)
  if (sgp_config.HORIZONTAL_TRANSMISSION_COMPATIBILITY_MODE() == "always") {
    fun_base_horizontal_transmission_compatibility_check = [](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool { return true; };
  } else if (sgp_config.HORIZONTAL_TRANSMISSION_COMPATIBILITY_MODE() == "task-match") {
    fun_base_horizontal_transmission_compatibility_check = [this](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool {
      const auto& host_profile = fun_get_host_task_profile(host);
      const auto& sym_profile = fun_get_sym_task_profile(sym);
      return fun_task_profile_compatibility_check(host_profile, sym_profile);
    };
  } else if (sgp_config.HORIZONTAL_TRANSMISSION_COMPATIBILITY_MODE() == "tag-match") {
    fun_base_horizontal_transmission_compatibility_check = [this](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool {
      return fun_tag_compatibility_check(host, sym);
    };
  } else {
    std::cout << "Unrecognized HORIZONTAL_TRANSMISSION_COMPATIBILITY_MODE: " << sgp_config.HORIZONTAL_TRANSMISSION_COMPATIBILITY_MODE() << std::endl;
    std::cout << "Exiting." << std::endl;
    exit(-1);
  }

  // Setup ousting HT compatibility (governs whether symbionts can infect a full host)
  if (sgp_config.OUSTING_MODE() == "off") {
     fun_ousting_horizontal_transmission_compatibility_check = [](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool { return false; };
  } else if (sgp_config.OUSTING_MODE() == "always") {
    fun_ousting_horizontal_transmission_compatibility_check = [](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool { return true; };
  } else if (sgp_config.OUSTING_MODE() == "task-match") {
    fun_ousting_horizontal_transmission_compatibility_check = [this](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool { 
      const auto& host_profile = fun_get_host_task_profile(host);
      const auto& sym_profile = fun_get_sym_task_profile(sym);
      return fun_task_profile_compatibility_check(host_profile, sym_profile);
    };
  } else if (sgp_config.OUSTING_MODE() == "task-profile-stronger-or-equal-match") {
    fun_ousting_horizontal_transmission_compatibility_check = [this](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool { 
      const emp::BitVector& host_task_profile = fun_get_host_task_profile(host);
      const emp::BitVector& sym_profile = fun_get_sym_task_profile(sym);
      const size_t match_strength = utils::MatchingOnesCount(
        sym_profile,
        host_task_profile
      );
      bool strongest_match = true;
      for (emp::Ptr<Organism> org_ptr : host.GetSymbionts()) {
        emp::Ptr<sgp_sym_t> endosym_ptr = static_cast<sgp_sym_t*>(org_ptr.Raw());
        const emp::BitVector& endosym_profile = fun_get_sym_task_profile(*endosym_ptr);
        const size_t endosym_match_strength = utils::MatchingOnesCount(
          endosym_profile,
          host_task_profile
        );
        if (match_strength < endosym_match_strength) {
          strongest_match = false;
          break;
        }
      }
      return strongest_match;
    };
  } else if (sgp_config.OUSTING_MODE() == "task-profile-strictly-stronger-match") {
    fun_ousting_horizontal_transmission_compatibility_check = [this](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool { 
      const emp::BitVector& host_task_profile = fun_get_host_task_profile(host);
      const emp::BitVector& sym_profile = fun_get_sym_task_profile(sym);
      const size_t match_strength = utils::MatchingOnesCount(
        sym_profile,
        host_task_profile
      );
      bool strongest_match = true;
      for (emp::Ptr<Organism> org_ptr : host.GetSymbionts()) {
        emp::Ptr<sgp_sym_t> endosym_ptr = static_cast<sgp_sym_t*>(org_ptr.Raw());
        const emp::BitVector& endosym_profile = fun_get_sym_task_profile(*endosym_ptr);
        const size_t endosym_match_strength = utils::MatchingOnesCount(
          endosym_profile,
          host_task_profile
        );
        if (match_strength <= endosym_match_strength) {
          strongest_match = false;
          break;
        }
      }
      return strongest_match;
    };
  } else if (sgp_config.OUSTING_MODE() == "tag-match") {
    fun_ousting_horizontal_transmission_compatibility_check = [this](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool { 
      return fun_tag_compatibility_check(host, sym);
    };
  } else if (sgp_config.OUSTING_MODE() == "tag-stronger-or-equal-match") {
    if(sgp_config.TAG_MATCHING() == false) {
      std::cout << "Tag matching must be on for tags to be used!" << std::endl;
      std::cout << "Exiting." << std::endl;
      exit(-1);
    }

    fun_ousting_horizontal_transmission_compatibility_check = [this](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool { 
      const double tag_distance = (*tag_metric)(host.GetTag(), sym.GetTag());
      bool strongest_match = true;
      for (emp::Ptr<Organism> endosym_ptr : host.GetSymbionts()) {
        const double endosym_tag_distance = (*tag_metric)(host.GetTag(), endosym_ptr->GetTag());
        if (endosym_tag_distance < tag_distance) {
          strongest_match = false;
          break;
        }
      }
      return strongest_match;
    };
  } else if (sgp_config.OUSTING_MODE() == "tag-strictly-stronger-match") {
    if(sgp_config.TAG_MATCHING() == false) {
      std::cout << "Tag matching must be on for tags to be used!" << std::endl;
      std::cout << "Exiting." << std::endl;
      exit(-1);
    }
    
    fun_ousting_horizontal_transmission_compatibility_check = [this](
      sgp_host_t& host,
      sgp_sym_t& sym
    ) -> bool { 
      const double tag_distance = (*tag_metric)(host.GetTag(), sym.GetTag());
      bool strongest_match = true;
      for (emp::Ptr<Organism> endosym_ptr : host.GetSymbionts()) {
        const double endosym_tag_distance = (*tag_metric)(host.GetTag(), endosym_ptr->GetTag());
        if (endosym_tag_distance <= tag_distance) {
          strongest_match = false;
          break;
        }
      }
      return strongest_match;
    };
  } else {
    std::cout << "Unrecognized OUSTING_MODE: " << sgp_config.OUSTING_MODE() << std::endl;
    std::cout << "Exiting." << std::endl;
    exit(-1);
  }
  



  // Setup HT compatibility (combo base + ousting)
  if(sgp_config.OUSTING() == false){
    fun_horizontal_transmission_compatibility_check = fun_base_horizontal_transmission_compatibility_check;
  } else{
    if(sgp_config.SYM_LIMIT() > 1){
      fun_horizontal_transmission_compatibility_check = [this](
        sgp_host_t& host,
        sgp_sym_t& sym
      ) -> bool { 
        if(host.GetSymbionts().size() < sgp_config.SYM_LIMIT()){
          return fun_base_horizontal_transmission_compatibility_check(host, sym);
        } else {
          return fun_ousting_horizontal_transmission_compatibility_check(host, sym);
        }
      };
    } else { // avoid the config check if it's unnecessary
      fun_horizontal_transmission_compatibility_check = [this](
        sgp_host_t& host,
        sgp_sym_t& sym
      ) -> bool { 
        if(!host.HasSym()){
          return fun_base_horizontal_transmission_compatibility_check(host, sym);
        } else {
          return fun_ousting_horizontal_transmission_compatibility_check(host, sym);
        }
      };
    }
  }
}

void SGPWorld::SetupFindHostForHorizontalTransmission() {
  // Setup function that gets host neighbor (used for symbiont)
  // TODO - add different configuration options for this?
  fun_find_host_for_horizontal_trans = [this](
    emp::Ptr<sgp_sym_t> sym_parent_ptr,
    const emp::WorldPosition& parent_pos
  ) -> std::optional<emp::WorldPosition> {
    for (size_t attempt_i = 0; attempt_i < sgp_config.FIND_NEIGHBOR_HOST_ATTEMPTS(); ++attempt_i) {
      const size_t host_world_id = parent_pos.GetPopID();
      emp::WorldPosition candidate_pos(GetRandomNeighborPos(host_world_id));
      if (candidate_pos.IsValid() && IsOccupied(candidate_pos) && candidate_pos.GetIndex() != host_world_id) {
        emp::Ptr<Organism> prospective_org_ptr = GetOrgPtr(candidate_pos.GetIndex());
        emp_assert(prospective_org_ptr->IsHost());
        emp::Ptr<sgp_host_t> prospective_host_ptr = static_cast<sgp_host_t*>(prospective_org_ptr.Raw());

        const bool compatible = fun_horizontal_transmission_compatibility_check(
          *prospective_host_ptr,
          *sym_parent_ptr
        );

        if (compatible) {
          return std::optional<emp::WorldPosition>{candidate_pos};
        }
      }
    }
    return std::nullopt;
  };
}
}
#endif