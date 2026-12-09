#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <parser.h>

FILE *source, *output;

int main(int argc, char const *argv[])
{
	// Command-line arguments
	if (argc < 2 || argc > 3) { // Require an input and at most one output
		fprintf(stderr, "Usage: %s input [output]\n", argv[0]);
		return EXIT_FAILURE;
	}

	// Open the source file
	source = fopen(argv[1], "r");
	if (!source) {
		perror(argv[1]);
		return EXIT_FAILURE;
	}

	// Output path and file safety
	const char *outputfname = argc > 2 ? argv[2] : "a.out"; // Default assembly filename
	struct stat input_info, output_info;
	if (fstat(fileno(source), &input_info) < 0) { // Read the input file identity
		perror(argv[1]);
		fclose(source);
		return EXIT_FAILURE;
	}
	if (lstat(outputfname, &output_info) == 0) { // Inspect the destination if it exists
		if (!S_ISREG(output_info.st_mode) ||
		    (input_info.st_dev == output_info.st_dev && input_info.st_ino == output_info.st_ino)) { // Prevent overwriting the source
			fprintf(stderr, "%s: output must be a regular file distinct from the input\n",
			        outputfname);
			fclose(source);
			return EXIT_FAILURE;
		}
	} else if (errno != ENOENT) { // A missing destination is allowed
		perror(outputfname);
		fclose(source);
		return EXIT_FAILURE;
	}

	// Temporary file in the destination directory
	const char suffix[] = ".mypas-XXXXXX";
	const char *slash = strrchr(outputfname, '/'); // Find the output directory
	size_t directory_length = slash ? (size_t)(slash - outputfname + 1) : 0; // Include the trailing slash
	char *temporary = malloc(directory_length + sizeof suffix);
	if (!temporary) {
		perror("malloc");
		fclose(source);
		return EXIT_FAILURE;
	}
	memcpy(temporary, outputfname, directory_length); // Keep the temporary file beside the destination
	memcpy(temporary + directory_length, suffix, sizeof suffix);

	// Keep the previous output until compilation succeeds.
	int fd = mkstemp(temporary); // Create a unique temporary file
	if (fd < 0) {
		perror(outputfname);
		free(temporary);
		fclose(source);
		return EXIT_FAILURE;
	}

	int status = EXIT_FAILURE;
	output = fdopen(fd, "w"); // Use the descriptor as an output stream
	if (!output) {
		perror(outputfname);
		close(fd);
		fclose(source);
	} else {
		// Compile the source
		program();

		// Check read and write failures
		int input_failed = ferror(source); // Detect read failures
		if (fclose(source) == EOF) input_failed = 1;
		if (input_failed) fprintf(stderr, "%s: error reading input\n", argv[1]);

		int output_failed = ferror(output);
		if (fclose(output) == EOF) output_failed = 1; // Catch buffered write failures
		if (output_failed) fprintf(stderr, "%s: error writing output\n", outputfname);

		// Publish only after successful compilation
		if (syn_errors || sem_errors) {
			fprintf(stderr, "%d syntax error(s), %d semantic error(s)\n", syn_errors, sem_errors);
		} else if (!input_failed && !output_failed) {
			if (rename(temporary, outputfname) == 0) status = EXIT_SUCCESS; // Replace the destination atomically
			else perror(outputfname);
		}
	}
	// Discard failed output
	if (status != EXIT_SUCCESS) unlink(temporary); // Remove only the temporary file
	free(temporary);
	return status;
}
