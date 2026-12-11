class MetaPop : public emp::World<SymWorld> {
public: 

  using base_world_t = emp::World<SymWorld>;

protected:

  emp::Ptr<SymConfigBase> my_config = NULL;

public: 
  MetaPop(emp::Random& _random, emp::Ptr<SymConfigBase> _config) : emp::World<SymWorld>(_random) {
    //set up data manager that symworlds will use
    // set up symworlds with unique random seeds!
    
  }

}