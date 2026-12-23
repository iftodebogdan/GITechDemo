import os
import time
import subprocess
import logging
import sys

# Prevent compiling imported .py into .pyc
sys.dont_write_bytecode = True

sys.path.append(os.path.join(os.path.dirname(os.path.realpath(__file__)), "..", "framework", "scripts"))

import utils



#############################################################################
#       Arguments:                                                          #
#---------------------------------------------------------------------------#
#   'x86' to use the 32 bit version of the tools                            #
#   'x64' to use the 64 bit version of the tools (default)                  #
#   'rebuild' to force rebuilding all data assets                           #
#############################################################################



def Run():
    #################
    # Configuration #
    #################

    # Path to folder with data build scripts (relative to this script's folder)
    dataSrcDir = "/../assets/"

    # List of scripts to run for building data
    dataBuildScript = [
        "compile_sponza_model.py",
        "compile_pbr_materials.py",
        "compile_utility_textures.py"
        ]

    #################



    # Start timer
    start = time.clock()

    # Compile data
    if(dataBuildScript):
        absDataSrcDir = os.path.realpath(utils.GetScriptAbsolutePath() + dataSrcDir)
        logging.info("Starting data build process...")
        logging.info("Data source directory: " + absDataSrcDir)
        logging.info("")
        for script in dataBuildScript:
            logging.info("Running script: \"" + script + "\"")
            proc = subprocess.Popen( \
                ['python.exe', '-u', absDataSrcDir + "/" + script] + sys.argv[1:], \
                stdout = subprocess.PIPE, \
                stderr = subprocess.STDOUT, \
                cwd = absDataSrcDir)
            for line in iter(proc.stdout.readline, ""):
                logging.info(line.replace('\n', '').replace('\r', ''))
            if proc.wait() != 0:
                logging.info(script + " has failed!")
                return 1
            logging.info("")



    # Done! Print some info.
    logging.info("Done compiling data in " + str(time.clock() - start) + " seconds.")

    return 0

########



##############
# Run script #
##############

if __name__ == "__main__":
    utils.SetupLogging("DataBuild")
    sys.exit(Run())
