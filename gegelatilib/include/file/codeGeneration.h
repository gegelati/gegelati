#ifndef FILE_CODE_GENERATION_H
#define FILE_CODE_GENERATION_H

#include <cstdint>
#include <map>
#include <memory>
#include <ostream>
#include <set>
#include <string>
#include <vector>

class Individual;

namespace Representations {
    class Representation;
}

namespace File {

    /**
     * \brief Exports one or several individuals to C code, which gives the same results as Individual::execute without the library.
     *
     * The code is a folder, with two files per representation (its individuals), and two files to use them:
     * \code
     * best/
     *   inference.h, inference.c   // The only header to include: void inference(const double* in1, size_t* output);
     *   TPG.h, TPG.c               // TPG_12...
     *   LGP.h, LGP.c               // LGP_3, LGP_7...
     * \endcode
     *
     * Each individual is a C function, named by its representation and its ID as in the .dot files (e.g. "TPG_12"): the exported individuals, and the
     * ones they reference, directly or not (e.g. the members of the teams of a TPG). An individual referenced several times is written once. In each
     * file, they are in their order of use: the exported ones, the ones they reference, the ones referenced by these... The headers tell which
     * functions each one uses, and which ones use it.
     *
     * The file "inference.h" has a function per exported individual, e.g. "inference_TPG_12". If a single individual is exported, a function "inference"
     * is added, with the same parameters: its name does not change with the individual.
     *
     * The names of the representations are used in the names of the files and of the functions: they must be valid names in C, different from each other
     * by more than the case, and not "inference".
     *
     * The functions of two folders can have the same names: to use several individuals in the same program, export them together.
     *
     * There is one parameter per input of the individual, a pointer to its first element: an array has all its elements one after the other, the last
     * axis first. The result is written in output, in the same way. No memory is allocated.
     *
     * The body of each function is written by the representation (see Representations::Representation::generateCode). It can call other C functions,
     * given by Representations::Representation::getCodeFunctions: the output functions, e.g. "TanH", and the ones of the representation, e.g.
     * "bestProgram" for a TPG. In a file, the functions with the same code are written once. The instructions need a print template (see Instructions::Instruction).
     *
     * \code
     * File::CodeGeneration::exportToFolder("best", individual);
     * File::CodeGeneration::exportToFolder("population", individuals); // For a list of individuals.
     * \endcode
     */
    class CodeGeneration {
      public:
        /**
         * \brief Return the files of the C code of some individuals and of every individual they reference.
         *
         * \param[in] individuals the individuals to export.
         * \return the text of each file, by file name (e.g. "inference.c").
         * \throw std::runtime_error if the list is empty, if an individual is null, if one of the individuals is not valid, if two files
         * would have the same name, or if something cannot be written in C
         * (a representation, an output function, an instruction without print template, a type).
         */
        static std::map<std::string, std::string> generateFiles(const std::vector<std::shared_ptr<const Individual>>& individuals);

        /// Return the files of the C code of a single individual, see the generateFiles of a list.
        static std::map<std::string, std::string> generateFiles(const std::shared_ptr<const Individual>& individual)
        {
            return generateFiles(std::vector{individual});
        }

        /**
         * \brief Write the files of the C code in a folder.
         *
         * Nothing is written if the code cannot be generated. The folder is created if needed. The files with the same names are replaced, and the other
         * files of the folder are kept.
         *
         * \param[in] folderPath path of the folder.
         * \param[in] individuals the individuals to export.
         * \throw std::runtime_error if the code cannot be generated (see generateFiles), or if the folder or a file cannot be written.
         */
        static void exportToFolder(const std::string& folderPath, const std::vector<std::shared_ptr<const Individual>>& individuals);

        /// Write the files of the C code of a single individual in a folder, see the exportToFolder of a list.
        static void exportToFolder(const std::string& folderPath, const std::shared_ptr<const Individual>& individual)
        {
            exportToFolder(folderPath, std::vector{individual});
        }

        /**
         * \brief Return the name of the C function of an individual, e.g. "LGP_12".
         *
         * \param[in] individual the individual.
         */
        static std::string functionName(const Individual& individual);

      private:
        /// The exported individuals, once each.
        std::vector<std::shared_ptr<const Individual>> exported;
        /// The individuals written, in their order of use: the exported ones, then the ones they reference...
        std::vector<std::shared_ptr<const Individual>> individuals;
        /// Names of the functions using each individual, by ID.
        std::map<uint64_t, std::string> usedBy;
        /// Names of the representations of the individuals: there are two files for each one.
        std::set<std::string> representationNames;
        /// Text of each file, by file name.
        std::map<std::string, std::string> files;

        /// Fill exported, individuals and usedBy.
        void findIndividuals(const std::vector<std::shared_ptr<const Individual>>& exportedIndividuals);

        /// Fill representationNames. Throws if two files would have the same name.
        void findRepresentations();

        /// Write the two files of a representation: the functions of its individuals.
        void writeRepresentation(const std::string& representationName);

        /**
         * \brief Write the functions needed by a representation (see Representations::Representation::getCodeFunctions), except the ones already written.
         *
         * \param[in,out] fileMain the file.
         * \param[in] representation the representation.
         * \param[in,out] namesByCode the names of the functions already written in the file, by code.
         * \return the name of each function in the file: a number is added if another code has the same name, e.g. "TanH_2".
         */
        std::vector<std::string> writeFunctions(std::ostream& fileMain, const Representations::Representation& representation,
                                                std::map<std::string, std::string>& namesByCode) const;

        /// Write the files "inference.h" and "inference.c".
        void writeInference();

        /// Declaration of a C function with the parameters of an individual, without the final semicolon.
        std::string declaration(const std::string& name, const Individual& individual) const;

        /// Comment at the start of the files.
        std::string fileComment() const;

        /// Start of the headers, before the declarations.
        std::string headerStart() const;

        /// End of the headers, after the declarations.
        std::string headerEnd() const;
    };
}

#endif // FILE_CODE_GENERATION_H
