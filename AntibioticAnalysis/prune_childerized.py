from copy import copy
from operator import itemgetter

import sys

if(len(sys.argv) < 4):
    print("pass last_update input_file output_file")
    exit(1)

in_file_name = sys.argv[2]
last_update = sys.argv[1]
in_file = open(in_file_name,'r')
out_file_name = sys.argv[3]

taxa = {}

header = next(in_file).strip().split(',')
ancestor_i = header.index('ancestor_list') 
id_i = header.index('id')
dest_i = header.index('destruction_time')


######## READ TAXA INTO DICTIONARY ########

for line in in_file:
    line = line.strip().split(',')

    # mark this org's parent as having a child
    if(line[ancestor_i] == '[NONE]'): continue
    else:
        parent = line[ancestor_i][1:-1]
        if(parent not in taxa): # if not already marked, mark this parent as having a child
            taxa[parent] = 1
in_file.close()


######## WRITE PHYLOGENY TO FILE ########
in_file = open(in_file_name, 'r')
out_file = open(out_file_name, 'w')
out_file.write(next(in_file))
for line in in_file:
    line = line.strip().split(',')
    # only write taxa which are either parents or end-of-exp leaves
    if(line[id_i] in taxa or line[dest_i] == last_update):
        out_file.write(','.join(line) + '\n')

out_file.close()
in_file.close()