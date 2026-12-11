from copy import copy
from operator import itemgetter

import sys

if(len(sys.argv) < 4):
    print("pass last_update input_file output_file")
    exit(1)

last_update = int(sys.argv[1])
in_file = open(sys.argv[2],'r')
out_file_name = sys.argv[3]

taxa = {}

header = next(in_file).strip().split(',')
origin_i = header.index('origin_time') - 1
dest_i = header.index('destruction_time') - 1
ancestor_i = header.index('ancestor_list') - 1
children_i = len(header) 



######## READ TAXA INTO DICTIONARY ########

fake_parent_id = -1
for line in in_file:
    line = line.strip().split(',')
    line.append(line[0]) # taxon label
    line[origin_i + 1] = int(line[origin_i + 1])
    if(line[dest_i + 1] == 'inf'): line[dest_i + 1] = last_update
    else: line[dest_i + 1] = int(line[dest_i + 1])

    # add an individual & its data to the dictionary of taxa 
    if(line[0] in taxa): 
        line.append(taxa[line[0]][children_i]) # children have already been found
    else:
        line.append([]) # list of children
    
    taxa[line[0]] = line[1:]
    
    # add self to its parent's list of children
    if(line[ancestor_i + 1] == '[NONE]'): continue
    else:
        parent = line[ancestor_i + 1][1:-1]
        if(parent in taxa): # parent exists
            taxa[parent][children_i].append((line[0],int(line[origin_i + 1])))
        else: # parent doesn't exist
            taxa[parent] = [None]*children_i
            taxa[parent].append([(line[0],int(line[origin_i + 1]))])

    # track value after which to start adding fake parent ids
    if(int(line[0]) > fake_parent_id): fake_parent_id = int(line[0])
in_file.close()


######## ADD FAKE CHILDREN & ANCESTORS FOR PERSISTENT TAXA ########

original_parents = list(taxa.keys()) # static list
for parent in original_parents:
    if(taxa[parent][children_i]):


        # sort list of children by their origin time, s.t. each fake parent child is the next fake
        # parent child's parent
        children = sorted(taxa[parent][children_i],key=itemgetter(1))

        # edge case: all children spawn at destruction_time of parent; make no clones 
        if(children[0][1] == children[-1][1] == taxa[parent][dest_i]): continue

        # TODO: could save a memory by writing parent once we've made a fake parent child of it 
        # -- since any sucessive child taxa will track the fake parent
         
        fake_parent_id += 1
        prev_parent = parent
        cur_origin_time = children[0][1]

        for child_pair in children:
            child_id = child_pair[0]
            child_origin = child_pair[1]

            # each child has equal to or later origin time as the preceeding child
            # if the origin times are equal, set the parent to the prev parent
            # else, make up a new fake parent clone & set it and the current child to as descendents of the prev parent

            # set up parent if: not tied with prev, or first child 
            if(child_origin != cur_origin_time or child_id == children[0][0]):
                if(child_origin != cur_origin_time):
                    cur_origin_time = child_origin
                    prev_parent = str(fake_parent_id)
                    fake_parent_id += 1
                taxa[str(fake_parent_id)] = copy(taxa[prev_parent][:-1])
                taxa[str(fake_parent_id)].append([])
                taxa[str(fake_parent_id)][origin_i] = cur_origin_time
                taxa[str(fake_parent_id)][ancestor_i] = '[' +prev_parent+ ']'
                taxa[prev_parent][dest_i] = cur_origin_time

            # child and fake parent are both descendents of the prev fake (or not fake) parent
            taxa[child_id][ancestor_i] = '[' + prev_parent + ']'





######## WRITE PHYLOGENY TO FILE ########

fake_parent_id += 100
fake_root = ['0']*(len(header)+1)
fake_root[0] = fake_root[-1] = str(fake_parent_id)
fake_root[ancestor_i + 1] = '[NONE]'

out_file = open(out_file_name,'w')
out_file.write(','.join(header)+ ',taxon_label,group_label'+'\n')
out_file.write(','.join(fake_root) + '\n')
for taxon in taxa: 
    if(taxa[taxon][ancestor_i] == '[NONE]'):
        taxa[taxon][ancestor_i] = '[' +str(fake_parent_id)+ ']'
    #taxa[taxon]taxon)
    out_file.write(taxon + ',' + ','.join(map(str,taxa[taxon][:-2])) + ',' + str(taxon) + ',' + str(taxa[taxon][-2]) +'\n')
out_file.close()

