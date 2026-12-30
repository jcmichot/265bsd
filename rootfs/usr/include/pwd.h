#ifndef BSD65_pwd
#define BSD65_pwd
struct	passwd { /* see getpwent(3) */
	char	*pw_name;
	char	*pw_passwd;
	int	pw_uid;
	int	pw_gid;
	int	pw_quota;
	char	*pw_comment;
	char	*pw_gecos;
	char	*pw_dir;
	char	*pw_shell;
};

extern struct passwd *getpwent(),*getpwnam(),*getpwuid();
extern int setpwent(),endpwent();
/* getpw needs a 256-byte destination. */
extern int getpw();
#endif
