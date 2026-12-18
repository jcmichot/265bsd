#include <sys/types.h>
struct	stat
{
	dev_t	st_dev;
	ino_t	st_ino;
	int st_mode;
	int	st_nlink;
	int  	st_uid;
	int  	st_gid;
	dev_t	st_rdev;
	int st_size[2];
	int st_atime[2];
	int st_mtime[2];
	int st_ctime[2];
};

#define	S_IFMT	0170000		
#define		S_IFDIR	0040000	
#define		S_IFCHR	0020000	
#define		S_IFBLK	0060000	
#define		S_IFREG	0100000	
#define		S_IFMPC	0030000	
#define		S_IFMPB	0070000	
#define	S_ISUID	0004000		
#define	S_ISGID	0002000		
#define	S_ISVTX	0001000		
#define	S_IREAD	0000400		
#define	S_IWRITE	0000200		
#define	S_IEXEC	0000100		
