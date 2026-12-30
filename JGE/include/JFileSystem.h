#ifndef _J_FILE_SYSTEM_H_
#define _J_FILE_SYSTEM_H_

#include "zfsystem.h"
#include <string>
using zip_file_system::filesystem;
using zip_file_system::izfstream;
using namespace std;

#include "unzip/unzip.h"

using namespace std;

//////////////////////////////////////////////////////////////////////////
/// Interface for low level file access with ZIP archive support. All
/// file operations in JGE are handled through this class so if a ZIP
/// archive is attached, all the resources will be loaded from the
/// archive file.
///
//////////////////////////////////////////////////////////////////////////

//What is in a zip file, read in large pieces: 16 bytes for each file. (It was a map with all the names, read with four small reads per
//file: for the 3600 pictures of MB1 that took seconds from a memory card, and 300 KB.) Only files stored without compression are listed.
class JZipCache {
public:
  JZipCache() : mBase(0), mAt(0), mLeft(0), mReady(false) {}
  
  //Finds the list of files. begin and end: where the zip is in the stream (it can be inside of another one)
  bool start(std::istream& zip, std::streamoff begin, std::streamoff end);
  //Reads the next piece of the list. True: that was all
  bool step(std::istream& zip);
  bool ready() const { return mReady; }
  bool find(const string& name, filesystem::limited_file_info& info) const;
  size_t size() const { return mFiles.size(); }

private:
  struct Entry
  {
      unsigned int a, b, offset, size; //a and b: two sums of the name. Two names of one zip with both the same: 1 in 10^12
      bool operator<(const Entry& other) const { return a != other.a ? a < other.a : b < other.b; }
  };
  static void sumsOf(const char * name, size_t length, Entry& entry);
  void finish();

  vector<Entry> mFiles;
  vector<char> mRest; //the beginning of an entry whose end is in the next piece
  std::streamoff mBase, mAt;
  size_t mLeft;
  bool mReady;
};

class JFileSystem {
private:
    string mSystemFSPath, mUserFSPath;
    filesystem * mSystemFS, * mUserFS;
	static JFileSystem* mInstance;
    izfstream mFile;

	map<string,JZipCache *>mZipCache;
    unsigned int mZipCachedElementsCount;
	string mZipFileName;
    int mFileSize;
	char *mPassword;
	bool mZipAvailable;
  	void preloadZip(const string& filename);
	izfstream mZipFile;
    filesystem::limited_file_info * mCurrentFileInZip; //NULL or &mFoundInZip
    filesystem::limited_file_info mFoundInZip;
    std::streamoff mZipBegin, mZipEnd; //where the attached zip is in mZipFile

    std::vector<std::string>& scanRealFolder(const std::string& folderName, std::vector<std::string>& results);

public:


	//////////////////////////////////////////////////////////////////////////
	/// Attach ZIP archive to the file system.
	///
	/// @param zipfile - Name of ZIP archive.
	/// @param password - Password for the ZIP archive. Default is NULL.
	///
	/// @return Status of the attach operation.
	///
	//////////////////////////////////////////////////////////////////////////
	bool AttachZipFile(const string &zipfile, char *password = NULL);

	//////////////////////////////////////////////////////////////////////////
	/// Release the attached ZIP archive.
	///
	//////////////////////////////////////////////////////////////////////////
	void DetachZipFile();

    //Reads a piece (32 KB at the most) of the list of files of the attached zip. True: the list is complete, or there is none.
    //OpenFile does this by itself, all at once
    bool IndexZipFile();

    // Manually Clear the zip cache
    void clearZipCache();

	//////////////////////////////////////////////////////////////////////////
	/// Get the singleton instance
	///
	//////////////////////////////////////////////////////////////////////////
	static JFileSystem* GetInstance();

	static void Destroy();

    // closes temporary files when the machine goes to sleep
    void Pause();
	//////////////////////////////////////////////////////////////////////////
	/// Open file for reading.
	///
	//////////////////////////////////////////////////////////////////////////
	bool OpenFile(const string &filename);

    //Fills the vector results with a list of children of the given folder
    std::vector<std::string>& scanfolder(const std::string& folderName, std::vector<std::string>& results);
    std::vector<std::string> scanfolder(const std::string& folderName);
	//////////////////////////////////////////////////////////////////////////
	/// Read data from file.
	///
	/// @param buffer - Buffer for reading.
	/// @param size - Number of bytes to read.
	///
	/// @return Number of bytes read.
	///
	//////////////////////////////////////////////////////////////////////////
	int ReadFile(void *buffer, int size);

	//////////////////////////////////////////////////////////////////////////
	/// Get size of file.
	///
	//////////////////////////////////////////////////////////////////////////
	int GetFileSize();
    int GetFileSize(izfstream & file);

	//////////////////////////////////////////////////////////////////////////
	/// Close file.
	///
	//////////////////////////////////////////////////////////////////////////
	void CloseFile();

	//////////////////////////////////////////////////////////////////////////
	/// Set root for all the following file operations
	///
	/// @resourceRoot - New root.
	///
	//////////////////////////////////////////////////////////////////////////
	void SetSystemRoot(const string& resourceRoot);
    string GetSystemRoot() { return mSystemFSPath; };

	void SetUSerRoot(const string& resourceRoot);
    string GetUserRoot() { return mUserFSPath; };

    bool openForRead(izfstream & File, const string & FilePath);
    bool readIntoString(const string & FilePath, string & target);
    bool openForWrite(ofstream & File, const string & FilePath, ios_base::openmode mode = ios_base::out );
    bool Rename(string from, string to);
    bool Remove(string aFile);

    //Returns true if strFilename exists somewhere in the fileSystem
    bool FileExists(const string& strFilename);

    //Returns true if strdirname exists somewhere in the fileSystem, and is a directory
    bool DirExists(const string& strDirname);

    bool MakeDir(const string & dir);

    static void init( const string & userPath, const string & systemPath = "");



    // AVOID Using This function!!!
    /*
    This function is deprecated, but some code is still using it
    It used to give a pathname to a file in the file system.
    Now with the support of zip resources, a pathname does not make sense anymore
    However some of our code still relies on "physical" files not being in zip.
    So this call is now super heavy: it checks where the file is, and if it's in a zip, it extracts
    it to the user Filesystem, assuming that whoever called this needs to access the file through its pathname later on
    */
    string GetResourceFile(string filename);

protected:
	JFileSystem(const string & userPath, const string & systemPath = "");
	~JFileSystem();


};





#endif
