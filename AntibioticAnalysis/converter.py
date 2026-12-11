import alifedata_phyloinformatics_convert as apc
import pandas
import io
import pathlib
import sys

if(len(sys.argv) < 3):
    print("pass input_file output_file")
    exit(1)
input_file = sys.argv[1]
output_file = sys.argv[2]

alife_df = pandas.read_csv(input_file)
converter = apc.RosettaTree(alife_df)


apc.alife_dataframe_to_dendropy_trees(alife_df,setattrs=['destruction_time'],setup_edge_lengths=True)[0].write_to_path(dest=pathlib.Path(output_file),schema="newick")


