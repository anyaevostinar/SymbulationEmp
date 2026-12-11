import os
import subprocess
import sys


def process_systematics(input_csv, meta_csv, output_nwk, last_update):
    base_name = os.path.splitext(input_csv)[0]
    childerized_csv = f"{base_name}_childerized.csv"
    pruned_csv = f"{base_name}_pruned.csv"

    print(f"=== Processing {input_csv} ===")

    # Step 1: Childerize
    print("1/3 Running childerizer.py...")
    subprocess.run(
        [
            sys.executable,
            "childerizer.py",
            str(last_update),
            input_csv,
            childerized_csv,
        ],
        check=True,
    )  #[cite: 3]

    # Step 2: Prune (Outputs metadata CSV used by R/ggtree)
    print(f"2/3 Running prune_childerized.py -> saving as {meta_csv}...")
    subprocess.run(
        [
            sys.executable,
            "prune_childerized.py",
            str(last_update),
            childerized_csv,
            meta_csv,
        ],
        check=True,
    )  #[cite: 1]

    # Step 3: Convert to Newick
    print(f"3/3 Running converter.py on {meta_csv}...")
    subprocess.run(
        [sys.executable, "converter.py", meta_csv, output_nwk], check=True
    )  #[cite: 2]

    print(f"Done! Created: {meta_csv} and {output_nwk}\n")

if __name__ == "__main__":
    # Update this to match your run's final update/generation step
    LAST_UPDATE = 100

    # Run for Host
    process_systematics("../Phylo_track/HostSnapshot_Phylo_trackPhylogeny__data_UPDATE"+str(LAST_UPDATE)+"_SEED15.data", "host_meta.csv",
        "host_tree.nwk", LAST_UPDATE)

    # Run for Symbiont
    process_systematics(
        "../Phylo_track/SymSnapshot_Phylo_trackPhylogeny__data_UPDATE"+str(LAST_UPDATE)+"_SEED15.data", 
        "sym_meta.csv",
        "sym_tree.nwk", LAST_UPDATE
    )