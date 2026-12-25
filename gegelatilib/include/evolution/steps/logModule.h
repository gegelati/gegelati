#ifndef EVOLUTION_LOG_MODULE_H
#define EVOLUTION_LOG_MODULE_H

#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "evolution/module.h"
#include "evolution/steps/lambdaStep.h"
#include "evolution/steps/logColumnStep.h"

namespace Evolution {

    /**
     * \brief Module writing the progress of the evolution: one row per generation, made of the columns it holds (see LogColumnStep).
     *
     * The initialization of the module writes the header (the headings of the columns) and the row of the initial state, the generation 0.
     * At each generation, the columns compute their values, then the row is written.
     *
     * The columns are modules: they are added, found, replaced and removed by name like any step (their name is their heading), and can
     * run only every few generations. The usual log of a population (generation, size, fitness and times) is built by BasicLogConfig.
     *
     * By default the values are aligned in columns of a given width, to read them in a console. With a separator (e.g. ";") they are
     * only separated by it, to write a file (e.g. a CSV) read by another tool. Several logs can write to different streams.
     *
     * \code
     * std::shared_ptr<LogModule> log = BasicLogConfig().buildModule();
     * // nbOffspring(data, offspring) returns the number of offspring.
     * log->insertBefore("T_Gen", std::make_shared<LogColumnStep>("Offspring", [offspring](const EvolutionData& data) { return nbOffspring(data, offspring); }, 0, std::set<std::string>{offspring}));
     * module->addSubModule(log);
     * \endcode
     */
    class LogModule : public Module {
        protected:
            /// Stream receiving the log.
            std::ostream* output;

            /// File receiving the log when the module writes to a file (see the constructor with a path), null otherwise.
            std::unique_ptr<std::ofstream> file;

            /// Path of the file, empty if the log is not written in its own file.
            std::string filePath;

            /// Separator of the values, empty to align them in columns of columnWidth characters.
            std::string separator;

            /// Width of the columns when there is no separator.
            size_t columnWidth = 14;

            /// Write a line made of the given texts.
            void writeLine(const std::vector<std::string>& texts);

            /// Write the header: the headings of the columns.
            void writeHeader();

            /// Write the row of the current generation, with the values computed by the columns.
            void writeRow(const EvolutionData& data);

            /// Write the header, then the row of the initial state (the initialization of the module).
            void writeInitialRows(EvolutionData& data);

            /**
             * \brief Open the file receiving the log, which then replaces the output.
             *
             * \param[in] path path of the file, overwritten.
             * \throw std::runtime_error if the file cannot be opened.
             */
            void openFile(const std::string& path);

        public:
            /**
             * \brief Constructor, without columns.
             *
             * \param[in] output stream receiving the log, it must outlive the module.
             * \param[in] separator separator of the values, empty to align the values in columns (see setColumnWidth).
             * \param[in] name name of the module.
             */
            LogModule(std::ostream& output, std::string separator = "", std::string name = "Log")
                : Module(std::move(name)), output{&output}, separator{std::move(separator)}
            {
                // The initialization writes the header, then the row of the initial state.
                this->initialization = std::make_shared<LambdaStep>("WriteHeader", [this](EvolutionData& data) { this->writeInitialRows(data); });
            }

            /**
             * \brief Constructor writing the log to a file, without columns.
             *
             * \param[in] path path of the file, overwritten, opened by the constructor and owned by the module.
             * \param[in] separator separator of the values (e.g. "," or ";" for a CSV), empty to align the values in columns.
             * \param[in] name name of the module.
             * \throw std::runtime_error if the file cannot be opened.
             */
            LogModule(const std::string& path, std::string separator = "", std::string name = "Log")
                : LogModule(std::cout, std::move(separator), std::move(name))
            {
                this->openFile(path);
            }

            /**
             * \brief Set the width of the columns, used when there is no separator.
             *
             * \param[in] width number of characters of each column.
             */
            void setColumnWidth(size_t width) { this->columnWidth = width; }

            /// Inherited from Module: computes the columns, then writes the row.
            virtual void apply(EvolutionData& data) override;

            /// Return the path of the file, empty if the log is not written in its own file.
            const std::string& getFilePath() const { return this->filePath; }

            /// Return the separator of the values, empty to align them in columns of columnWidth characters.
            const std::string& getSeparator() const { return this->separator; }

            /// Return the width of the columns when there is no separator.
            size_t getColumnWidth() const { return this->columnWidth; }
    };

}; // namespace Evolution

#endif // EVOLUTION_LOG_MODULE_H
