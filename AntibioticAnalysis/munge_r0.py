import os.path
import gzip

folder = '..'

treatment_folders = ["MOI100_R0_Seed"]
reps = range(11,17)
header = "uid treatment rep update r0\n"

outputFileName = "munged_r0.dat"

outFile = open(outputFileName, 'w')
outFile.write(header)

for t in treatment_folders:
    for r in reps:
        fname = folder + "/"+t + str(r) + "/AntibioticResistance_data.csv"
        uid = t + "_" + str(r)
        curFile = open(fname, 'r')
        for line in curFile:
            if (line[0] != "u"):
                splitline = line.strip().split(',')
                
                outstring1 = "{} {} {} {} {}\n".format(uid, t, r, splitline[0], splitline[1])
                outFile.write(outstring1)
        curFile.close()
outFile.close()
