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
	if (argc < 2 || argc > 3) {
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
	const char *outputfname = argc > 2 ? argv[2] : "a.out";
	struct stat input_info, output_info;
	if (fstat(fileno(source), &input_info) < 0) {
		perror(argv[1]);
		fclose(source);
		return EXIT_FAILURE;
	}
	if (lstat(outputfname, &output_info) == 0) {
		if (!S_ISREG(output_info.st_mode) ||
		    (input_info.st_dev == output_info.st_dev && input_info.st_ino == output_info.st_ino)) {
			fprintf(stderr, "%s: output must be a regular file distinct from the input\n",
			        outputfname);
			fclose(source);
			return EXIT_FAILURE;
		}
	} else if (errno != ENOENT) {
		perror(outputfname);
		fclose(source);
		return EXIT_FAILURE;
	}

	// Temporary file in the destination directory
	const char suffix[] = ".mypas-XXXXXX";
	const char *slash = strrchr(outputfname, '/');
	size_t directory_length = slash ? (size_t)(slash - outputfname + 1) : 0;
	char *temporary = malloc(directory_length + sizeof suffix);
	if (!temporary) {
		perror("malloc");
		fclose(source);
		return EXIT_FAILURE;
	}
	memcpy(temporary, outputfname, directory_length);
	memcpy(temporary + directory_length, suffix, sizeof suffix);

	// Keep the previous output until compilation succeeds.
	int fd = mkstemp(temporary);
	if (fd < 0) {
		perror(outputfname);
		free(temporary);
		fclose(source);
		return EXIT_FAILURE;
	}

	int status = EXIT_FAILURE;
	output = fdopen(fd, "w");
	if (!output) {
		perror(outputfname);
		close(fd);
		fclose(source);
	} else {
		// Compile the source
		program();

		// Check read and write failures
		int input_failed = ferror(source);
		if (fclose(source) == EOF) input_failed = 1;
		if (input_failed) fprintf(stderr, "%s: error reading input\n", argv[1]);

		int output_failed = ferror(output);
		if (fclose(output) == EOF) output_failed = 1;
		if (output_failed) fprintf(stderr, "%s: error writing output\n", outputfname);

		// Publish only after successful compilation
		if (syn_errors || sem_errors) {
			fprintf(stderr, "%d syntax error(s), %d semantic error(s)\n", syn_errors, sem_errors);
		} else if (!input_failed && !output_failed) {
			if (rename(temporary, outputfname) == 0) status = EXIT_SUCCESS;
			else perror(outputfname);
		}
	}
	// Discard failed output
	if (status != EXIT_SUCCESS) unlink(temporary);
	free(temporary);
	return status;
}
