require(ggplot2)
install.packages("viridis")
library(viridis)

#Set your working directory to the Analysis folder for your project

#Read in the data
initial_data <- read.table("munged_nand_count.dat", h=T)
lookup <- c(
  "NoAnti_Seed" = "No Antibiotics",
  "Anti_Seed"   = "Antibiotics"
)

r0_data <- read.table("munged_r0.dat", h=T)
#Filter out nan
r0_data <- subset(r0_data, !is.na(r0))

initial_data$Treatment <- lookup[initial_data$treatment]

final_update <- subset(initial_data, update == "2000")

#Plot the symbiont nand counts
ggplot(data=final_update, aes(x=treatment, y=sym_nand_count, color=treatment)) + geom_boxplot(alpha=0.5, outlier.size=0) + ylab("Final Nand Count") + xlab("Treatment") + theme(panel.background = element_rect(fill='white', colour='black')) + theme(panel.grid.major = element_blank(), panel.grid.minor = element_blank()) + guides(fill=FALSE) + scale_color_manual(name="Treatment", values=viridis(2))

# Over time Task

ggplot(data = initial_data, aes(x = update, y = sym_nand_count, group = Treatment, color = Treatment, fill = Treatment)) + stat_summary(fun.data = "mean_cl_boot", geom = "ribbon", alpha = 0.2, color = NA) + stat_summary(fun.data = "mean_cl_boot", geom = "line") + scale_color_manual(values = viridis(2)) + scale_fill_manual(values = viridis(2)) + labs(x = "Evolutionary time (in updates)", y = "Mean Antiobitic Resistance in Plasmids") + theme_bw() + theme(panel.grid.major = element_blank(), panel.grid.minor = element_blank()) + guides(fill = "none")

# By rep
ggplot(data = initial_data, aes(x = update, y = sym_nand_count, group = Treatment, color = Treatment, fill = Treatment)) + stat_summary(fun.data = "mean_cl_boot", geom = "ribbon", alpha = 0.2, color = NA) + stat_summary(fun.data = "mean_cl_boot", geom = "line") + scale_color_manual(values = viridis(2)) + scale_fill_manual(values = viridis(2)) + labs(x = "Evolutionary time (in updates)", y = "Mean Antiobitic Resistance in Plasmids") + theme_bw() + theme(panel.grid.major = element_blank(), panel.grid.minor = element_blank()) + guides(fill = "none") + facet_wrap(~rep)

# R0 over time
ggplot(data = r0_data, aes(x = update, y = r0)) + stat_summary(fun.data = "mean_cl_boot", geom = "ribbon", alpha = 0.2, color = NA) + stat_summary(fun.data = "mean_cl_boot", geom = "line") + scale_color_manual(values = viridis(1)) + scale_fill_manual(values = viridis(1)) + labs(x = "Time in updates", y = expression(Mean ~ R[0]-within)) + theme_bw() + theme(panel.grid.major = element_blank(), panel.grid.minor = element_blank()) + guides(fill = "none")

## phylogeny?
if (!requireNamespace("BiocManager", quietly = TRUE))
  install.packages("BiocManager")

BiocManager::install("ggtree")

library(ggtree)
library(ggnewscale)
library(dplyr)
library(ggplot2)
library(viridis)
library(tidyverse)
library(scico)
library(phytools)
library(TreeDist)
library(Quartet)

# read trees
post <- ""
host_tree <- read.tree("host_tree.nwk")
host_meta <- read_csv("host_meta.csv",col_names =T)
sym_tree <- read.tree("sym_tree.nwk")
sym_meta <- read_csv("sym_meta.csv",col_names =T)


# plot
## pheno trees


p1 <- ggtree(host_tree,aes(color=mean_int_val)) %<+% host_meta +
  scale_color_gradientn(colours = scico(30, palette = 'berlin'), name="Taxon", limits=c(-1,1))
p1 + theme_tree2() + ggtitle("Host tree")

p2 <- ggtree(sym_tree,aes(color=mean_int_val)) %<+% sym_meta +
  scale_color_gradientn(colours = scico(30, palette = 'berlin'), name="Taxon", limits=c(-1,1))
p2 + theme_tree2() + ggtitle("Symbiont tree")

