#ifndef BSD65_grp
#define BSD65_grp
struct	group { /* see getgrent(3) */
	char	*gr_name;
	char	*gr_passwd;
	int	gr_gid;
	char	**gr_mem;
};

extern struct group *getgrent(),*getgrnam(),*getgrgid();
extern int setgrent(),endgrent();
#endif
