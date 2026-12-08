// qtbase builds syncqt with -DQT_NAMESPACE="", which isn't an identifier
#define QT_NAMESPACE ""

int main()
{
    return 0;
}
